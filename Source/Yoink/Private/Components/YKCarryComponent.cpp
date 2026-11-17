#include "Components/YKCarryComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Item/YKBaseItem.h"
#include "Item/UseAble/YKDrinkItem.h"
#include "Item/UseAble/YKSnackItem.h"
#include "Characters/YKPlayerCharacter.h"
#include "Core/YKDataTables.h"
#include "Core/YKPlayerState.h"
#include "GameFramework/PlayerState.h"
#include "Item/YKBaseWeapon.h"
#include "Item/YKRangedWeapon.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "EngineUtils.h"
#include "Components/WidgetComponent.h"
#include "Components/ProgressBar.h"
#include "Blueprint/UserWidget.h"

namespace
{
	//내려놓을 위치를 캐릭터 캡슐 바깥으로 더 띄우는 여유 거리임. 단위는 cm
	constexpr float DropForwardMargin = 5.0f;

	//바닥을 찾을 때 캡슐 아래로 더 내려가 확인하는 거리임. 단위는 cm
	constexpr float DropTraceExtraDepth = 180.0f;

	//공중에서 내려놓을 때 캡슐 아래로 바닥을 찾는 거리임. 단위는 cm
	constexpr float AirDropTraceDepth = 2000.0f;

	//물리를 끈 아이템을 붙일 바닥을 찾는 최대 거리임. 단위는 cm
	constexpr float SettleSnapTraceDepth = 3000.0f;

	//내려놓은 아이템이 바닥과 겹치지 않도록 띄우는 높이임. 단위는 cm
	constexpr float DropFloorClearance = 2.0f;

	//래그돌 낙하 속도를 읽을 골반 역할의 뼈 이름임
	const FName PelvisBoneName(TEXT("spine"));

	//후보 선택과 부착 직전에 같은 기준을 사용함. 물리로 떨어지는 중인 아이템은 멈춘 뒤에 주움
	bool IsPickupEligible(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->CanBePickedUp() && IsValid(Item->ItemMesh)
			&& Item->ItemMesh->Mobility == EComponentMobility::Movable && !Item->ItemMesh->IsSimulatingPhysics();
	}

	//바닥에 닿은 뒤 물리를 끌 때까지 기다리는 시간임. 단위는 초임. 구르거나 밀려서 잠들지 않는 아이템도 이 시간 뒤에는 멈춤
	constexpr float DroppedItemStopDelay = 1.5f;

	//부딪힌 면이 이보다 위를 향해야 바닥으로 봄. 약 45도 경사까지임. 벽에 맞은 것은 세지 않음
	constexpr float FloorNormalMinZ = 0.7f;

	//이보다 빠르게 내려가는 중이면 아직 떨어지는 것으로 봄. 단위는 cm/s임
	constexpr float FallingSpeed = 100.0f;

	//떨어진 아이템을 다시 확인하는 간격임. 단위는 초임
	constexpr float RestCheckInterval = 0.25f;

	//물리로 떨어지는 중인 아이템인지 확인함. 그사이 주웠거나 반납했으면 아님
	bool IsDroppedItemFalling(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->HasAuthority() && Item->ItemState == EYKItemState::Dropped
			&& IsValid(Item->ItemMesh) && Item->ItemMesh->IsSimulatingPhysics();
	}

	//떨어진 아이템의 물리를 끄고 그 자리에서 다시 주울 수 있게 함
	void StopDroppedItemPhysics(AYKBaseItem* Item);

	//낙하한 아이템만 검사하며, 떨어뜨린 캐릭터가 사라져도 아이템이 멈출 때까지 확인함
	void CheckDroppedItemRest(AYKBaseItem* Item)
	{
		if (!IsDroppedItemFalling(Item))
		{
			return;
		}

		if (Item->ItemMesh->IsAnyRigidBodyAwake())
		{
			//움직이고 있으면 물리를 유지하고 다시 확인함. 아이템이 삭제되면 예약도 끝남
			FTimerHandle NextCheck;
			Item->GetWorldTimerManager().SetTimer(NextCheck, FTimerDelegate::CreateWeakLambda(Item, [Item]()
			{
				CheckDroppedItemRest(Item);
			}), RestCheckInterval, false);
			return;
		}

		StopDroppedItemPhysics(Item);
	}

	void StopDroppedItemPhysics(AYKBaseItem* Item)
	{
		Item->ItemMesh->SetNotifyRigidBodyCollision(false);
		Item->ItemMesh->SetSimulatePhysics(false);

		//튀어 오른 순간이나 다른 물체 위에서 멈춰도 공중에 남지 않게 바로 아래 고정 바닥에 붙임
		const FBoxSphereBounds Bounds = Item->ItemMesh->Bounds;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemSettleSnap), false, Item);
		FHitResult Hit;
		if (Item->GetWorld()->LineTraceSingleByObjectType(Hit, Bounds.Origin, Bounds.Origin - FVector::UpVector * SettleSnapTraceDepth,
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			const float Gap = Hit.Distance - Bounds.BoxExtent.Z - DropFloorClearance;
			if (Gap > 0.0f)
			{
				Item->AddActorWorldOffset(-FVector::UpVector * Gap, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}

		//바닥에 멈춘 무기는 일반 아이템처럼 캐릭터를 막음
		if (AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item))
		{
			Weapon->RefreshPawnCollision();
		}
		Item->ForceNetUpdate();
		// 아이템을 내려놓은 직후 Overlap 정보를 갱신
		if (IsValid(Item->InteractionCollision))
		{
			Item->InteractionCollision->UpdateOverlaps();
		}

		// 현재 월드에 존재하는 DepositPoint 검사
		for (TActorIterator<AYKStealDepositPoint> It(Item->GetWorld()); It; ++It)
		{
			AYKStealDepositPoint* DepositPoint = *It;

			if (IsValid(DepositPoint))
			{
				DepositPoint->TryScoreItemIfOverlapping(Item);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[ItemCarry][Server] Settled=%s Location=%s"), *Item->GetName(), *Item->GetActorLocation().ToCompactString());
	}

	//바닥에 닿고 기다린 뒤에 불림. 구르는 중이어도 물리를 끔
	void StopDroppedItemAfterLanding(AYKBaseItem* Item)
	{
		if (!IsDroppedItemFalling(Item))
		{
			return;
		}

		//턱에서 굴러떨어져 아직 내려가는 중이면 공중에서 멈추지 않게 조금 뒤에 다시 확인함
		if (Item->ItemMesh->GetPhysicsLinearVelocity().Z < -FallingSpeed)
		{
			FTimerHandle NextCheck;
			Item->GetWorldTimerManager().SetTimer(NextCheck, FTimerDelegate::CreateWeakLambda(Item, [Item]()
			{
				StopDroppedItemAfterLanding(Item);
			}), RestCheckInterval, false);
			return;
		}

		StopDroppedItemPhysics(Item);
	}
}

void UYKCarryComponent::ApplyCharacterStats(const FYKCharacterStatsRow& Stats)
{
	CarrySpeedLossPerWeight = Stats.CarrySpeedLossPerWeight;
	CarryMinSpeedMultiplier = Stats.CarryMinSpeedMultiplier;
	UseSeconds = Stats.UseSeconds;
	WeaponPickupSeconds = Stats.WeaponPickupSeconds;
	EnemyDepositPickupSeconds = Stats.EnemyDepositPickupSeconds;
	CoopPickupExponent = Stats.CoopPickupExponent;
}

UYKCarryComponent::UYKCarryComponent()
{
	//운반 상태는 입력과 이벤트로만 바뀌므로 매 프레임 갱신하지 않음
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UYKCarryComponent::BeginPlay()
{
	Super::BeginPlay();

	//쓰러짐은 서버에서 판정하므로 서버에서만 상태 변화를 구독함
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	if (UYKStatusEffectComponent* StatusEffect = Owner->FindComponentByClass<UYKStatusEffectComponent>())
	{
		StatusEffect->OnStatusChanged.AddUniqueDynamic(this, &UYKCarryComponent::HandleStatusChanged);
	}
}

void UYKCarryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PickupTimer);
		World->GetTimerManager().ClearTimer(PickupWidgetTimer);
	}
	if (AActor* Owner = GetOwner())
	{
		if (UYKStatusEffectComponent* StatusEffect = Owner->FindComponentByClass<UYKStatusEffectComponent>())
		{
			StatusEffect->OnStatusChanged.RemoveDynamic(this, &UYKCarryComponent::HandleStatusChanged);
		}

		//캐릭터가 파괴되어도 들고 있던 아이템은 월드에 남김
		if (Owner->HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			ReleaseCarriedItem(EYKItemReleaseReason::Cleanup);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UYKCarryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UYKCarryComponent, CarriedItems);
	//진행률은 줍는 본인 화면에만 그림
	DOREPLIFETIME_CONDITION(UYKCarryComponent, PickupProgress, COND_OwnerOnly);
}

AYKBaseItem* UYKCarryComponent::GetCarriedItem() const
{
	return CarriedItems.IsEmpty() ? nullptr : CarriedItems.Last().Get();
}

bool UYKCarryComponent::IsCarrying() const
{
	return !CarriedItems.IsEmpty();
}

float UYKCarryComponent::GetGroundSpeedMultiplier() const
{
	//무기는 속도를 줄이지 않고, 일반 아이템은 든 무게 합계에 비례해 느려짐. 무게 0인 과자·음료는 감속 없음
	int32 TotalWeight = 0;
	for (const AYKBaseItem* Item : CarriedItems)
	{
		if (IsValid(Item) && !Item->IsA<AYKBaseWeapon>())
		{
			TotalWeight += FMath::Max(0, Item->ItemWeight);
		}
	}
	return FMath::Max(CarryMinSpeedMultiplier, 1.0f - TotalWeight * CarrySpeedLossPerWeight);
}

bool UYKCarryComponent::AllowsWallJump() const
{
	//무기도 손에 든 아이템이므로 빈손일 때만 벽점프를 허용함
	return !IsCarrying();
}

bool UYKCarryComponent::CanCarry(const AYKBaseItem* Item) const
{
	if (!IsValid(Item) || CarriedItems.Contains(Item))
	{
		return false;
	}

	//무기는 단독으로만 들고, 무기를 든 동안에는 다른 아이템을 들 수 없음
	const AYKBaseItem* Last = GetCarriedItem();
	if (Item->IsA<AYKBaseWeapon>() || (Last && Last->IsA<AYKBaseWeapon>()))
	{
		return CarriedItems.IsEmpty();
	}
	return CarriedItems.Num() < CarrySocketNames.Num();
}

FName UYKCarryComponent::GetCarrySocketName(const AYKBaseItem* Item) const
{
	const AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item);
	if (!IsValid(Weapon))
	{
		//들고 있는 아이템은 지금 칸, 새 아이템은 다음 빈 칸의 소켓을 씀
		const int32 Index = CarriedItems.Contains(Item) ? CarriedItems.IndexOfByKey(Item) : CarriedItems.Num();
		return CarrySocketNames.IsValidIndex(Index) ? CarrySocketNames[Index] : NAME_None;
	}

	//공격 분기와 같은 무기 클래스를 기준으로 캐릭터의 손 소켓을 선택함
	static const FName MeleeSocket(TEXT("Weapon_Melee"));
	static const FName RangedSocket(TEXT("Weapon_Ranged"));
	const FName HandSocket = Weapon->IsA<AYKRangedWeapon>() ? RangedSocket : MeleeSocket;
	if (HasCarrySocket(HandSocket))
	{
		return HandSocket;
	}

	//전용 소켓이 없는 이전 캐릭터 메시에서는 기존 장착 위치를 사용함
	const FName WeaponSocket = Weapon->GetAttachSocketName();
	return HasCarrySocket(WeaponSocket) ? WeaponSocket : WeaponSocketName;
}

bool UYKCarryComponent::IsUsableItem(const AYKBaseItem* Item)
{
	//아이템 쪽에 사용 가능 여부를 묻는 함수가 생기면 그것으로 바꿈
	return IsValid(Item) && (Item->IsA<AYKSnackItem>() || Item->IsA<AYKDrinkItem>());
}

AYKBaseItem* UYKCarryComponent::FindUsableItem() const
{
	for (int32 Index = CarriedItems.Num() - 1; Index >= 0; --Index)
	{
		if (IsUsableItem(CarriedItems[Index]))
		{
			return CarriedItems[Index];
		}
	}
	return nullptr;
}

ACharacter* UYKCarryComponent::GetOwnerCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UYKCarryComponent::HasCarrySocket(FName SocketName) const
{
	const ACharacter* Character = GetOwnerCharacter();
	return Character && Character->GetMesh() && Character->GetMesh()->DoesSocketExist(SocketName);
}

void UYKCarryComponent::OnRep_CarriedItems(const TArray<AYKBaseItem*>& PreviousItems)
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return;
	}

	//빠진 아이템은 무시 대상에서 빼고 남은 아이템은 다시 넣음
	for (AYKBaseItem* Item : PreviousItems)
	{
		if (IsValid(Item) && !CarriedItems.Contains(Item))
		{
			Character->MoveIgnoreActorRemove(Item);
			//서버는 충돌 설정 복제가 없어서 여기서 무기의 Pawn 충돌을 맞춤. 클라이언트는 무기 쪽 OnRep에서 맞춤
			if (AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item))
			{
				Weapon->RefreshPawnCollision();
			}
		}
	}
	for (AYKBaseItem* Item : CarriedItems)
	{
		if (IsValid(Item))
		{
			Character->MoveIgnoreActorAdd(Item);
			if (AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item))
			{
				Weapon->RefreshPawnCollision();
			}
		}
	}
}

void UYKCarryComponent::CommitCarriedItems(const TArray<AYKBaseItem*>& PreviousItems)
{
	OnRep_CarriedItems(PreviousItems);
	if (ACharacter* Character = GetOwnerCharacter())
	{
		Character->ForceNetUpdate();
	}
}

void UYKCarryComponent::HandleStatusChanged(EYKStatusEffect NewStatus)
{
	//쓰러지면 줍던 것도 취소함
	if (NewStatus == EYKStatusEffect::Ragdoll)
	{
		CancelPickup();
	}

	//T 입력과 실제 피격 모두 서버에서 래그돌로 전환될 때 같은 경로로 놓음
	if (NewStatus == EYKStatusEffect::Ragdoll && IsCarrying())
	{
		ReleaseCarriedItem(EYKItemReleaseReason::Ragdoll);
	}
}

void UYKCarryComponent::BeginPickup(AYKBaseItem* Item, float HeldSeconds)
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority())
	{
		return;
	}

	CancelPickup();
	const float Seconds = GetPickupSeconds(Item);
	if (!Item || Seconds <= HeldSeconds)
	{
		OnPickupFinished.Broadcast(Item, false, TryCarry(Item));
		return;
	}

	PickupProgress.Item = Item;
	PickupProgress.StartTime = GetServerTime() - HeldSeconds;
	PickupProgress.Duration = Seconds;
	PickupProgress.bUse = false;
	PickupBaseSeconds = Seconds;
	PickupJoinTime = GetServerTime() - HeldSeconds;
	// 줍기 진행률 UI 표시
	UpdatePickupWidget();
	GetWorld()->GetTimerManager().SetTimer(PickupTimer, this, &UYKCarryComponent::UpdatePickup, 0.05f, true);
	//이미 팀원이 줍는 중이면 바로 그 진행을 따라가게 함
	UpdatePickup();
}

bool UYKCarryComponent::IsCoopPickupValid() const
{
	const ACharacter* Character = GetOwnerCharacter();
	AYKBaseItem* Item = PickupProgress.Item;
	return !PickupProgress.bUse && Character && IsPickupEligible(Item) && IsValid(Item->InteractionCollision)
		&& Item->InteractionCollision->IsOverlappingComponent(Character->GetCapsuleComponent()) && CanCarry(Item);
}

void UYKCarryComponent::GetCoopPickupGroup(TArray<UYKCarryComponent*>& OutGroup) const
{
	OutGroup.Reset();
	OutGroup.Add(const_cast<UYKCarryComponent*>(this));
	const ACharacter* Character = GetOwnerCharacter();
	const AYKPlayerState* MyState = Character ? Character->GetPlayerState<AYKPlayerState>() : nullptr;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	//팀이 없으면 혼자 주움. 상대 팀은 서로 돕지 않고 각자 진행해서 먼저 끝낸 쪽이 가져감
	if (!MyState || MyState->GetTeamId() == EYKTeam::None || !GameState)
	{
		return;
	}
	for (APlayerState* OtherState : GameState->PlayerArray)
	{
		const AYKPlayerState* OtherYKState = Cast<AYKPlayerState>(OtherState);
		const APawn* OtherPawn = OtherState ? OtherState->GetPawn() : nullptr;
		UYKCarryComponent* Other = OtherPawn ? OtherPawn->FindComponentByClass<UYKCarryComponent>() : nullptr;
		if (!Other || Other == this || !OtherYKState || OtherYKState->GetTeamId() != MyState->GetTeamId()
			|| Other->PickupProgress.Item != PickupProgress.Item || !Other->IsCoopPickupValid())
		{
			continue;
		}
		OutGroup.Add(Other);
	}
	//먼저 누른 사람이 앞장섬. 같은 시각이면 순서를 고정하려고 주소로 정함
	OutGroup.Sort([](const UYKCarryComponent& A, const UYKCarryComponent& B)
	{
		return A.PickupJoinTime != B.PickupJoinTime ? A.PickupJoinTime < B.PickupJoinTime : &A < &B;
	});
}

void UYKCarryComponent::BeginUse(AYKBaseItem* Item, float HeldSeconds)
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority())
	{
		return;
	}

	CancelPickup();
	if (!IsUsableItem(Item) || !CarriedItems.Contains(Item))
	{
		OnPickupFinished.Broadcast(Item, true, false);
		return;
	}
	if (UseSeconds <= HeldSeconds)
	{
		OnPickupFinished.Broadcast(Item, true, UseCarriedItem(Item));
		return;
	}

	PickupProgress.Item = Item;
	PickupProgress.StartTime = GetServerTime() - HeldSeconds;
	PickupProgress.Duration = UseSeconds;
	PickupProgress.bUse = true;
	GetWorld()->GetTimerManager().SetTimer(PickupTimer, this, &UYKCarryComponent::UpdatePickup, 0.05f, true);
}

void UYKCarryComponent::CancelPickup()
{
	if (PickupProgress.Item)
	{
		FinishPickup(false);
	}
}

float UYKCarryComponent::GetPickupProgress() const
{
	if (!PickupProgress.Item || PickupProgress.Duration <= 0.0f)
	{
		return -1.0f;
	}
	return FMath::Clamp((GetServerTime() - PickupProgress.StartTime) / PickupProgress.Duration, 0.0f, 1.0f);
}

void UYKCarryComponent::OnRep_PickupProgress()
{
	UE_LOG(LogTemp, Warning,
		TEXT("[PickupUI] OnRep 호출됨 | Item: %s | Use: %d"),
		*GetNameSafe(PickupProgress.Item),
		PickupProgress.bUse
	);

	UpdatePickupWidget();
}

void UYKCarryComponent::UpdatePickupWidget()
{
	ACharacter* Character = GetOwnerCharacter();

	UE_LOG(LogTemp, Warning,
		TEXT("[PickupUI] Update | Character: %s | Local: %d"),
		*GetNameSafe(Character),
		Character ? Character->IsLocallyControlled() : false
	);

	if (!Character || !Character->IsLocallyControlled())
	{
		return;
	}

	// 줍기가 끝났거나 취소된 경우
	if (!IsValid(PickupProgress.Item) || PickupProgress.bUse)
	{
		GetWorld()->GetTimerManager().ClearTimer(PickupWidgetTimer);

		if (IsValid(DisplayedPickupItem) &&
			IsValid(DisplayedPickupItem->PickupProgressWidget))
		{
			DisplayedPickupItem->PickupProgressWidget->SetVisibility(false);
		}

		DisplayedPickupItem = nullptr;
		return;
	}

	// 이전 아이템의 UI 숨기기
	if (DisplayedPickupItem != PickupProgress.Item)
	{
		if (IsValid(DisplayedPickupItem) &&
			IsValid(DisplayedPickupItem->PickupProgressWidget))
		{
			DisplayedPickupItem->PickupProgressWidget->SetVisibility(false);
		}

		DisplayedPickupItem = PickupProgress.Item;
	}

	AYKBaseItem* Item = DisplayedPickupItem;

	if (!IsValid(Item) || !IsValid(Item->PickupProgressWidget))
	{
		return;
	}

	// 아이템 위젯 표시
	Item->PickupProgressWidget->SetVisibility(true);

	// 0.05초마다 진행률 갱신
	GetWorld()->GetTimerManager().SetTimer(
		PickupWidgetTimer,
		this,
		&UYKCarryComponent::UpdatePickupWidget,
		0.05f,
		true
	);

	// 현재 진행률 반영
	UUserWidget* Widget = Item->PickupProgressWidget->GetUserWidgetObject();

	if (!IsValid(Widget))
	{
		return;
	}

	UProgressBar* ProgressBar =
		Cast<UProgressBar>(Widget->GetWidgetFromName(TEXT("PB_PickupProgress")));

	if (IsValid(ProgressBar))
	{
		ProgressBar->SetPercent(GetPickupProgress());
	}
}

void UYKCarryComponent::UpdatePickup()
{
	//먹는 중에는 아이템을 계속 들고 있어야 함. 줍는 중에는 움직여도 되지만 상호작용 영역을 벗어나거나 다른 사람이 먼저 들면 취소함
	AYKBaseItem* Item = PickupProgress.Item;
	const bool bValid = PickupProgress.bUse ? CarriedItems.Contains(Item) : IsCoopPickupValid();
	if (!bValid)
	{
		FinishPickup(false);
		return;
	}

	if (!PickupProgress.bUse)
	{
		//[같이 훔치기] 같은 팀이 같은 아이템을 줍는 중이면 진행을 공유함
		TArray<UYKCarryComponent*> Group;
		GetCoopPickupGroup(Group);
		UYKCarryComponent* Leader = Group[0];
		if (Leader != this)
		{
			//도와주는 사람은 앞장선 사람의 진행을 그대로 보여 주고, 가져가는 건 앞장선 사람임
			//앞장선 사람이 범위를 벗어나면 다음 확인 때 내가 앞장서서 진행을 이어받음
			PickupProgress.StartTime = Leader->PickupProgress.StartTime;
			PickupProgress.Duration = Leader->PickupProgress.Duration;
			return;
		}
		//인원에 맞춰 걸리는 시간을 바꾸되, 지금까지 진행률은 그대로 이어지게 시작 시각을 다시 맞춤
		const float Duration = PickupBaseSeconds / FMath::Pow(static_cast<float>(Group.Num()), CoopPickupExponent);
		if (!FMath::IsNearlyEqual(Duration, PickupProgress.Duration))
		{
			const float Progress = GetPickupProgress();
			PickupProgress.Duration = Duration;
			PickupProgress.StartTime = GetServerTime() - Progress * Duration;
		}
	}

	if (GetPickupProgress() >= 1.0f)
	{
		FinishPickup(true);
	}
}

void UYKCarryComponent::FinishPickup(bool bComplete)
{
	AYKBaseItem* Item = PickupProgress.Item;
	const bool bUse = PickupProgress.bUse;
	GetWorld()->GetTimerManager().ClearTimer(PickupTimer);
	PickupProgress = FYKPickupProgress();
	UpdatePickupWidget();
	const bool bSuccess = bComplete && (bUse ? UseCarriedItem(Item) : TryCarry(Item));
	OnPickupFinished.Broadcast(Item, bUse, bSuccess);
}

bool UYKCarryComponent::UseCarriedItem(AYKBaseItem* Item)
{
	//아이템 쪽 UseItem은 마지막에 든 아이템인지 확인하므로 먹을 아이템을 맨 뒤로 옮긴 뒤 호출함
	AYKPlayerCharacter* Player = Cast<AYKPlayerCharacter>(GetOwner());
	const int32 Index = CarriedItems.IndexOfByKey(Item);
	if (!Player || Index == INDEX_NONE)
	{
		return false;
	}

	CarriedItems.RemoveAt(Index);
	CarriedItems.Add(Item);
	if (Item->UseItem(Player))
	{
		//먹은 아이템은 ConsumeCarriedItem에서 목록에서 빠졌으므로 남은 아이템의 칸을 다시 맞춤
		ReattachCarriedItems();
		return true;
	}

	CarriedItems.Remove(Item);
	CarriedItems.Insert(Item, Index);
	return false;
}

float UYKCarryComponent::GetPickupSeconds(const AYKBaseItem* Item) const
{
	//무기는 짧은 시간만 들여 줍게 하고, 나머지는 아이템 데이터 테이블의 줍는 시간(ItemGetTime)을 씀. 테스트 값이 있으면 그 값을 우선함
	if (!Item)
	{
		return 0.0f;
	}
	if (Item->IsA<AYKBaseWeapon>())
	{
		return WeaponPickupSeconds;
	}
	if (TestPickupSeconds > 0.0f)
	{
		return TestPickupSeconds;
	}
	return IsInEnemyDeposit(Item) ? EnemyDepositPickupSeconds : Item->GetPickupSeconds();
}

bool UYKCarryComponent::IsInEnemyDeposit(const AYKBaseItem* Item) const
{
	const ACharacter* Character = GetOwnerCharacter();
	const AYKPlayerState* MyState = Character ? Character->GetPlayerState<AYKPlayerState>() : nullptr;
	if (!Item || !MyState || MyState->GetTeamId() == EYKTeam::None)
	{
		return false;
	}
	//아지트 번호는 int32라서 Team0=0, Team1=1로 맞춰 비교함
	const int32 MyTeamIndex = static_cast<int32>(MyState->GetTeamId());
	for (TActorIterator<AYKStealDepositPoint> It(GetWorld()); It; ++It)
	{
		if (It->GetDepositTeamID() != MyTeamIndex && It->IsOverlappingActor(Item))
		{
			return true;
		}
	}
	return false;
}

float UYKCarryComponent::GetServerTime() const
{
	//서버와 클라이언트가 같은 기준으로 진행률을 계산하도록 서버 월드 시간을 씀
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f);
}

AYKBaseItem* UYKCarryComponent::FindPickupCandidate() const
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return nullptr;
	}

	//아이템의 상호작용 영역이 캐릭터 캡슐과 겹치는 경우만 후보로 삼음.
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	TArray<AActor*> Nearby;
	Capsule->GetOverlappingActors(Nearby, AYKBaseItem::StaticClass());

	AYKBaseItem* Candidate = nullptr;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (AActor* Actor : Nearby)
	{
		AYKBaseItem* Item = Cast<AYKBaseItem>(Actor);
		if (!IsPickupEligible(Item) || !IsValid(Item->InteractionCollision) ||
			!Item->InteractionCollision->IsOverlappingComponent(Capsule))
		{
			continue;
		}

		const double DistanceSq = FVector::DistSquared(Character->GetActorLocation(), Item->InteractionCollision->GetComponentLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			Candidate = Item;
		}
	}
	return Candidate;
}

bool UYKCarryComponent::TryCarry(AYKBaseItem* Item)
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority() || !CanCarry(Item))
	{
		return false;
	}

	const FName SocketName = GetCarrySocketName(Item);
	if (!IsPickupEligible(Item) || !HasCarrySocket(SocketName))
	{
		return false;
	}

	//소켓에 붙었을 때만 아이템 상태를 운반 중으로 바꿈. 실패하면 원래 위치와 회전으로 되돌림
	const FTransform Before = Item->GetActorTransform();

	//밟고 있는 아이템을 소켓으로 옮길 때 캐릭터까지 따라 올라가지 않도록 발판 연결을 먼저 끊음
	UPrimitiveComponent* PreviousBase = Character->GetMovementBase();
	const FName PreviousBaseBone = Character->GetBasedMovement().BoneName;
	const bool bStandingOnItem = PreviousBase && PreviousBase->GetOwner() == Item;
	if (bStandingOnItem)
	{
		Character->SetBase(nullptr);
	}

	if (!Item->IsA<AYKBaseWeapon>())
	{
		//아이템의 수평 방향을 유지하고, 앞 방향이 거의 수직이면 캐릭터 방향으로 세움
		FVector Forward = Item->GetActorForwardVector();
		Forward.Z = 0.0f;
		const float UprightYaw = Forward.Normalize() ? Forward.Rotation().Yaw : Character->GetActorRotation().Yaw;
		Item->SetActorRotation(FRotator(0.0f, UprightYaw, 0.0f), ETeleportType::TeleportPhysics);
	}

	if (!AttachToCarrySocket(Item, SocketName) || !Item->PickupItem())
	{
		Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Item->SetActorTransform(Before, false, nullptr, ETeleportType::TeleportPhysics);
		if (bStandingOnItem && IsValid(PreviousBase))
		{
			Character->SetBase(PreviousBase, PreviousBaseBone);
		}
		return false;
	}

	// 아이템의 마지막 운반자 기록 희중
	Item->SetLastCarrierPlayerState(Character->GetPlayerState());
	//

	Item->ForceNetUpdate();

	const TArray<AYKBaseItem*> PreviousItems(CarriedItems);
	CarriedItems.Add(Item);
	CommitCarriedItems(PreviousItems);

	return true;
}

bool UYKCarryComponent::AttachToCarrySocket(AYKBaseItem* Item, FName SocketName) const
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character || !IsValid(Item))
	{
		return false;
	}

	//무기는 손 소켓의 회전까지 따르고, 일반 운반물은 세운 방향을 유지한다.
	const bool bWeapon = Item->IsA<AYKBaseWeapon>();
	const FAttachmentTransformRules CarryRules(EAttachmentRule::SnapToTarget,
		bWeapon ? EAttachmentRule::SnapToTarget : EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false);
	if (!Item->AttachToComponent(Character->GetMesh(), CarryRules, SocketName))
	{
		return false;
	}

	if (!bWeapon)
	{
		//메시 피벗 대신 현재 자세에서의 밑면 중앙을 소켓에 맞춤
		const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(Item->GetActorTransform());
		const FVector BottomCenter = Bounds.Origin - FVector::UpVector * Bounds.BoxExtent.Z;
		const FVector SocketLocation = Character->GetMesh()->GetSocketLocation(SocketName);
		Item->AddActorWorldOffset(SocketLocation - BottomCenter, false, nullptr, ETeleportType::TeleportPhysics);
	}
	return true;
}

void UYKCarryComponent::ReattachCarriedItems()
{
	for (AYKBaseItem* Item : CarriedItems)
	{
		const FName SocketName = GetCarrySocketName(Item);
		if (IsValid(Item) && Item->GetAttachParentSocketName() != SocketName)
		{
			AttachToCarrySocket(Item, SocketName);
			Item->ForceNetUpdate();
		}
	}
}

bool UYKCarryComponent::FindDropTransform(AYKBaseItem* Item, FTransform& OutTransform) const
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return false;
	}

	//아이템 메시의 크기를 기준으로 밑면이 바닥에 닿을 위치를 구함
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	OutTransform = FTransform(FRotator(0.0f, Item->GetActorRotation().Yaw, 0.0f), FVector::ZeroVector, Item->GetActorScale3D());
	const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(OutTransform);
	const FVector Center = Character->GetActorLocation() + Character->GetActorForwardVector() *
		(Capsule->GetScaledCapsuleRadius() + Bounds.BoxExtent.Size2D() + DropForwardMargin);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemDrop), false, Character);
	Params.AddIgnoredActor(Item);
	FHitResult Hit;
	//공중에서는 발밑 바닥이 멀 수 있어 더 깊이 찾아 서 있을 때처럼 바로 바닥에 놓음
	const float TraceDepth = Capsule->GetScaledCapsuleHalfHeight() +
		(Character->GetCharacterMovement()->IsMovingOnGround() ? DropTraceExtraDepth : AirDropTraceDepth);

	//캐릭터와 내려놓을 위치 사이에 벽이 있으면 벽 너머에 아이템을 놓을 수 없음
	if (GetWorld()->LineTraceTestByChannel(Character->GetActorLocation(), Center, ECC_Visibility, Params) ||
		!GetWorld()->LineTraceSingleByChannel(Hit, Center, Center - FVector::UpVector * TraceDepth, ECC_Visibility, Params) ||
		!Character->GetCharacterMovement()->IsWalkable(Hit))
	{
		return false;
	}

	const FVector BoxCenter = Hit.ImpactPoint + FVector::UpVector * (Bounds.BoxExtent.Z + DropFloorClearance);
	OutTransform.SetLocation(BoxCenter - Bounds.Origin);
	return !GetWorld()->OverlapBlockingTestByChannel(BoxCenter, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeBox(Bounds.BoxExtent), Params);
}

bool UYKCarryComponent::ReleaseCarriedItem(EYKItemReleaseReason Reason)
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority() || !IsCarrying())
	{
		return false;
	}

	//직접 내려놓기는 마지막에 든 것 하나만 놓음
	if (Reason == EYKItemReleaseReason::Place)
	{
		return ReleaseItem(GetCarriedItem(), Reason);
	}

	//정리와 쓰러짐은 나중에 든 것부터 모두 놓음
	bool bReleased = false;
	for (int32 Index = CarriedItems.Num() - 1; Index >= 0; --Index)
	{
		bReleased |= ReleaseItem(CarriedItems[Index], Reason);
	}
	return bReleased;
}

bool UYKCarryComponent::ReleaseLastCarriedItem(EYKItemReleaseReason Reason)
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority() || !IsCarrying())
	{
		return false;
	}

	return ReleaseItem(GetCarriedItem(), Reason);
}

bool UYKCarryComponent::ReleaseItem(AYKBaseItem* Item, EYKItemReleaseReason Reason)
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority() || !IsValid(Item) || !CarriedItems.Contains(Item))
	{
		return false;
	}

	//이미 반납한 아이템을 다시 옮기지 않도록 이 캐릭터가 아직 들고 있는지 확인함
	if (Item->GetAttachParentActor() == Character && Item->ItemState == EYKItemState::Carried)
	{
		//무기는 세워진 채 바닥에 놓이지 않게 직접 내려놓을 때도 물리로 떨어뜨림
		const bool bRagdoll = Reason == EYKItemReleaseReason::Ragdoll;
		const bool bPlace = Reason == EYKItemReleaseReason::Place;
		const bool bThrow = bPlace && PlaceMode == EYKItemPlaceMode::Throw;
		bool bFall = bRagdoll || bThrow || (bPlace && PlaceMode == EYKItemPlaceMode::DropLikeWeapon) || Item->IsA<AYKBaseWeapon>();
		FTransform Destination = Item->GetActorTransform();
		if (!bFall)
		{
			FTransform FloorTransform;
			if (FindDropTransform(Item, FloorTransform))
			{
				Destination = FloorTransform;
			}
			else if (Reason == EYKItemReleaseReason::Place)
			{
				//공중에서 아래에 놓을 바닥이 없으면 실패시키지 않고 물리로 떨어뜨림
				if (Character->GetCharacterMovement()->IsMovingOnGround())
				{
					return false;
				}
				bFall = true;
			}
		}

		if (!Item->DropItem())
		{
			return false;
		}

		Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (bFall)
		{
			//바닥으로 옮기지 않고 부착 위치에서 분리해 골반의 속도와 중력으로 떨어뜨림
			FVector Velocity = bRagdoll ? Character->GetMesh()->GetPhysicsLinearVelocity(PelvisBoneName) : Character->GetVelocity() * DropVelocityScale;
			if (bThrow)
			{
				Velocity += Character->GetActorForwardVector() * ThrowForwardSpeed + FVector::UpVector * ThrowUpSpeed;
			}
			LaunchDroppedItem(Item, Velocity);
		}
		else
		{
			//일반 내려놓기는 바닥에 정지시킴. 이전 래그돌의 물리를 다시 켜지 않음
			Item->SetActorTransform(Destination, false, nullptr, ETeleportType::TeleportPhysics);
		}
		// 내려놓은 직후 Overlap 정보 갱신
		if (IsValid(Item->InteractionCollision))
		{
			Item->InteractionCollision->UpdateOverlaps();
		}

		// 현재 월드에 존재하는 DepositPoint 검사
		for (TActorIterator<AYKStealDepositPoint> It(GetWorld()); It; ++It)
		{
			AYKStealDepositPoint* DepositPoint = *It;

			if (IsValid(DepositPoint))
			{
				DepositPoint->TryScoreItemIfOverlapping(Item);
			}
		}
	}

	const TArray<AYKBaseItem*> PreviousItems(CarriedItems);
	CarriedItems.Remove(Item);
	ReattachCarriedItems();
	CommitCarriedItems(PreviousItems);
	return true;
}

bool UYKCarryComponent::ConsumeCarriedItem(AYKBaseItem* Item)
{

	ACharacter* Character = GetOwnerCharacter();

	// 서버 권한과 객체 유효성 확인
	if (!Character || !Character->HasAuthority() || !IsValid(Item))
	{
		return false;
	}

	// 실제로 현재 캐릭터가 운반 중인 아이템인지 확인
	if (!CarriedItems.Contains(Item) ||
		Item->GetAttachParentActor() != Character ||
		Item->ItemState != EYKItemState::Carried)
	{
		return false;
	}

	// 캐릭터와 아이템의 연결 해제
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// 운반 상태 해제와 클라이언트의 운반 상태 및 충돌 무시 관계 갱신
	const TArray<AYKBaseItem*> PreviousItems(CarriedItems);
	CarriedItems.Remove(Item);
	CommitCarriedItems(PreviousItems);

	// 소비한 아이템 제거
	Item->Destroy();

	return true;
}

bool UYKCarryComponent::DepositCarriedItem(int32 TeamID, int32& OutItemValue)
{
	OutItemValue = 0;

	ACharacter* Character = GetOwnerCharacter();
	AYKBaseItem* Item = GetCarriedItem();

	// 서버에서만 처리
	if (!Character || !Character->HasAuthority() || !IsValid(Item))
	{
		return false;
	}

	// 실제로 이 캐릭터가 운반 중인 아이템인지 확인
	if (Item->GetAttachParentActor() != Character ||
		Item->ItemState != EYKItemState::Carried)
	{
		return false;
	}

	// 현재 아이템 가치 확인
	const int32 ItemValue = Item->GetCurrentItemValue();

	if (ItemValue <= 0)
	{
		return false;
	}

	// 아이템 상태를 반납 완료로 변경
	if (!Item->DepositItem(TeamID))
	{
		return false;
	}

	// 캐릭터와 아이템의 연결 해제
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// 운반 상태 해제
	const TArray<AYKBaseItem*> PreviousItems(CarriedItems);
	CarriedItems.Remove(Item);
	ReattachCarriedItems();
	CommitCarriedItems(PreviousItems);

	// 점수로 반환할 가치 저장
	OutItemValue = ItemValue;

	return true;
}

void UYKCarryComponent::HandleDroppedItemHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	//캐릭터에 닿은 것은 세지 않음. 떨어뜨리자마자 쓰러진 몸에 닿아 공중에서 멈추는 것을 막음
	AYKBaseItem* Item = Cast<AYKBaseItem>(HitComponent->GetOwner());
	if (!Item || Cast<APawn>(OtherActor))
	{
		return;
	}

	//벽에 맞은 것은 세지 않고 바닥에 닿았을 때만 셈. 면의 방향으로 구분해서 레벨에 태그가 필요 없음
	if (Hit.ImpactNormal.Z < FloorNormalMinZ)
	{
		return;
	}

	//바닥에 처음 닿은 것만 받음
	HitComponent->OnComponentHit.RemoveDynamic(this, &UYKCarryComponent::HandleDroppedItemHit);
	HitComponent->SetNotifyRigidBodyCollision(false);

	FTimerHandle StopTimer;
	Item->GetWorldTimerManager().SetTimer(StopTimer, FTimerDelegate::CreateWeakLambda(Item, [Item]()
	{
		StopDroppedItemAfterLanding(Item);
	}), DroppedItemStopDelay, false);
}

void UYKCarryComponent::LaunchDroppedItem(AYKBaseItem* Item, const FVector& Velocity)
{
	if (!Item->ItemMesh->IsPhysicsCollisionEnabled())
	{
		Item->ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	Item->ItemMesh->SetEnableGravity(true);

	Item->ItemMesh->SetSimulatePhysics(true);

	if (Item->ItemMesh->IsSimulatingPhysics())
	{
		Item->ItemMesh->SetPhysicsLinearVelocity(Velocity);
		Item->ItemMesh->WakeAllRigidBodies();
		//바닥에 닿는 순간을 받으려고 충돌 알림을 켬
		Item->ItemMesh->SetNotifyRigidBodyCollision(true);
		Item->ItemMesh->OnComponentHit.AddUniqueDynamic(this, &UYKCarryComponent::HandleDroppedItemHit);
		UE_LOG(LogTemp, Log, TEXT("[ItemCarry][Server] RagdollDrop=%s Velocity=%s"), *Item->GetName(), *Velocity.ToCompactString());

		CheckDroppedItemRest(Item);
		return;
	}

	//물리를 켤 수 없는 메시는 공중에 남지 않도록 앞쪽 바닥에 내려놓음
	UE_LOG(LogTemp, Warning, TEXT("[ItemCarry][Server] %s cannot simulate physics; check mesh collision."), *Item->GetName());
	FTransform FloorTransform;
	if (FindDropTransform(Item, FloorTransform))
	{
		Item->SetActorTransform(FloorTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
}
