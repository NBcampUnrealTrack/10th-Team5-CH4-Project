#include "Components/YKCarryComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Item/YKBaseItem.h"
#include "Item/YKItemPhysics.h"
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
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#endif

namespace
{
	//Log LogTemp Verbose로 켜는 배치 진단. 후보별 로그 대신 한 번의 탐색 결과를 모아서 출력함.
	struct FCarryPlacementTrace
	{
		TMap<FName, int32> Rejections;
		FString FirstBlocker;
		void Reject(FName Reason, const FHitResult* Hit = nullptr)
		{
			++Rejections.FindOrAdd(Reason);
			if (Hit && FirstBlocker.IsEmpty())
			{
				FirstBlocker = FString::Printf(TEXT("%s/%s penetrating=%d normal=%s"),
					*GetNameSafe(Hit->GetActor()), *GetNameSafe(Hit->GetComponent()), Hit->bStartPenetrating, *Hit->ImpactNormal.ToString());
			}
		}
		void Report(const AYKBaseItem* Item, const FVector& Origin, bool bSuccess) const
		{
			FString Counts;
			for (const auto& Pair : Rejections)
			{
				Counts += FString::Printf(TEXT(" %s=%d"), *Pair.Key.ToString(), Pair.Value);
			}
			UE_LOG(LogTemp, Verbose, TEXT("[CarryPlacement] item=%s origin=%s success=%d%s blocker=%s"),
				*GetNameSafe(Item), *Origin.ToString(), bSuccess, *Counts, *FirstBlocker);
		}
	};
	//공중에서 내려놓을 때 캡슐 아래로 바닥을 찾는 거리임. 단위는 cm
	constexpr float AirDropTraceDepth = 2000.0f;

	//내려놓은 아이템이 바닥과 겹치지 않도록 띄우는 높이임. 단위는 cm
	constexpr float DropFloorClearance = 2.0f;
	constexpr float StackContactTolerance = 4.0f;

	bool IsWorldItem(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->CanBePickedUp() && !Item->GetAttachParentActor()
			&& IsValid(Item->ItemMesh) && IsValid(Item->ItemMesh->GetStaticMesh())
			&& !Item->ItemMesh->IsSimulatingPhysics();
	}

	FBox ItemBox(const AYKBaseItem* Item)
	{
		return Item->ItemMesh->CalcBounds(Item->ItemMesh->GetComponentTransform()).GetBox();
	}

	//복제된 메시 위치로 받침 관계를 판정하므로 원래 운반자가 사라져도 순서가 유지됨.
	bool IsAbove(const AYKBaseItem* Upper, const AYKBaseItem* Lower)
	{
		if (Upper == Lower || !IsWorldItem(Upper) || !IsWorldItem(Lower))
		{
			return false;
		}
		const FBox A = ItemBox(Upper);
		const FBox B = ItemBox(Lower);
		return A.GetCenter().Z > B.GetCenter().Z && FMath::Abs(A.Min.Z - B.Max.Z) <= StackContactTolerance
			&& A.Min.X < B.Max.X && A.Max.X > B.Min.X && A.Min.Y < B.Max.Y && A.Max.Y > B.Min.Y;
	}

	AYKBaseItem* FindItemAbove(const AYKBaseItem* Item)
	{
		for (TActorIterator<AYKBaseItem> It(Item->GetWorld()); It; ++It)
		{
			if (IsAbove(*It, Item))
			{
				return *It;
			}
		}
		return nullptr;
	}

	AYKBaseItem* StackTop(AYKBaseItem* Item)
	{
		while (AYKBaseItem* Above = FindItemAbove(Item))
		{
			Item = Above; //높이가 반드시 증가하므로 순환하지 않음.
		}
		return Item;
	}

	//윗물건의 구체가 손에 닿지 않아도 아래 받침이 범위 안이면 묶음 맨 위를 주울 수 있음.
	bool IsStackInRange(AYKBaseItem* Item, const ACharacter* Character)
	{
		TArray<AActor*> Nearby;
		Character->GetCapsuleComponent()->GetOverlappingActors(Nearby, AYKBaseItem::StaticClass());
		for (AActor* Actor : Nearby)
		{
			AYKBaseItem* Base = Cast<AYKBaseItem>(Actor);
			if (IsWorldItem(Base) && IsValid(Base->InteractionCollision)
				&& Base->InteractionCollision->IsOverlappingComponent(Character->GetCapsuleComponent())
				&& StackTop(Base) == Item)
			{
				return true;
			}
		}
		return false;
	}

	//메시 충돌 응답이 Ignore/Overlap이어도 운반물끼리 겹쳐 배치하지 않음.
	bool IntersectsWorldItem(AYKBaseItem* Item, const FBox& Box)
	{
		for (TActorIterator<AYKBaseItem> It(Item->GetWorld()); It; ++It)
		{
			if (*It != Item && IsWorldItem(*It) && Box.Intersect(ItemBox(*It)))
			{
				return true;
			}
		}
		return false;
	}

	//아이템을 놓은 뒤에도 운반자의 캡슐과 겹치지 않고 빠져나갈 직선 통로 하나는 남겨 둠.
	//래그돌 메시의 일시적인 자세 대신 기립 캡슐 크기로 검사함.
	bool LeavesExit(AYKBaseItem* Item, const FVector& Origin, const AActor* Carrier, const FBox& Placement, FCarryPlacementTrace& Trace)
	{
		const ACharacter* Character = Cast<ACharacter>(Carrier);
		if (!Character)
		{
			return true;
		}
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const float Radius = Capsule->GetScaledCapsuleRadius();
		const float HalfHeight = FMath::Max(Radius, Capsule->GetScaledCapsuleHalfHeight() - 2.0f);
		//아이템과의 여유 간격만 늘림. 월드 검사 캡슐까지 키우면 정상적으로 선 벽 옆에서도 모든 출구가 막힘.
		const FVector Extent(Radius + 8.0f, Radius + 8.0f, HalfHeight);
		const FBox Expanded = Placement.ExpandBy(Extent);
		if (Expanded.IsInsideOrOn(Origin))
		{
			Trace.Reject(TEXT("ExitItemOverlap"));
			return false;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CarryExit), false, Carrier);
		TArray<FBox> Obstacles;
		for (TActorIterator<AYKBaseItem> It(Item->GetWorld()); It; ++It)
		{
			Params.AddIgnoredActor(*It);
			if (*It != Item && IsWorldItem(*It))
			{
				Obstacles.Add(ItemBox(*It).ExpandBy(Extent));
			}
		}
		const float Distance = FMath::Max(200.0f, Placement.GetExtent().Size2D() * 2.0f + Radius * 2.0f);
		for (int32 Direction = 0; Direction < 32; ++Direction)
		{
			const FVector Delta = FVector::ForwardVector.RotateAngleAxis(Direction * 11.25f, FVector::UpVector) * Distance;
			const FVector End = Origin + Delta;
			if (FMath::LineBoxIntersection(Expanded, Origin, End, Delta)
				|| Obstacles.ContainsByPredicate([&](const FBox& Box)
				{
					return Box.IsInsideOrOn(Origin) || FMath::LineBoxIntersection(Box, Origin, End, Delta);
				}))
			{
				continue;
			}
			FHitResult Hit;
			if (!Item->GetWorld()->SweepSingleByChannel(Hit, Origin, End, FQuat::Identity, ECC_Pawn,
				FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
			{
				return true;
			}
			Trace.Reject(TEXT("ExitWorldSweep"), &Hit);
		}
		Trace.Reject(TEXT("ExitNoRoute"));
		return false;
	}

	bool FindStackPlacement(AYKBaseItem* Item, const FVector& Origin, const AActor* Carrier, FTransform& OutTransform, FCarryPlacementTrace& Trace)
	{
		UWorld* World = Item->GetWorld();
		FCollisionQueryParams SpaceParams(SCENE_QUERY_STAT(CarryStack), false);
		SpaceParams.AddIgnoredActor(Item);
		//쓰러진 운반자 자신의 캡슐/래그돌이 배치를 막지 않도록 제외함.
		if (Carrier)
		{
			SpaceParams.AddIgnoredActor(Carrier);
		}
		FCollisionQueryParams PathParams(SCENE_QUERY_STAT(CarryStackPath), false, Carrier);
		for (TActorIterator<AYKBaseItem> It(World); It; ++It)
		{
			PathParams.AddIgnoredActor(*It);
		}
		for (TActorIterator<AYKBaseItem> It(World); It; ++It)
		{
			AYKBaseItem* Support = *It;
			if (Support == Item || !IsWorldItem(Support) || FindItemAbove(Support))
			{
				continue;
			}
			const FBox Base = ItemBox(Support);
			if (FVector::DistSquared2D(Origin, Base.GetCenter()) > FMath::Square(300.0f)
				|| FMath::Abs(Base.Max.Z - Origin.Z) > 300.0f)
			{
				continue;
			}
			const FRotator Rotation(0.0f, Support->GetActorRotation().Yaw, 0.0f);
			const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(FTransform(Rotation, FVector::ZeroVector, Item->GetActorScale3D()));
			const FVector Center(Base.GetCenter().X, Base.GetCenter().Y, Base.Max.Z + DropFloorClearance + Bounds.BoxExtent.Z);
			if (Bounds.BoxExtent.X > Base.GetExtent().X + 0.5f || Bounds.BoxExtent.Y > Base.GetExtent().Y + 0.5f
				|| IntersectsWorldItem(Item, FBox(Center - Bounds.BoxExtent, Center + Bounds.BoxExtent))
				|| World->LineTraceTestByChannel(Origin, Center, ECC_Visibility, PathParams)
				|| World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
					FCollisionShape::MakeBox(Bounds.BoxExtent), SpaceParams))
			{
				continue;
			}
			//금괴의 경사진 가장자리/음각 대신 실제 배치에 사용하는 단순 충돌의 중앙 받침 면을 검사함.
			//전체 크기와 주변 공간은 위에서 검사하며, 중앙 한 점만 걸친 배치를 막도록 안쪽 네 점도 확인함.
			const FBox Local = Item->ItemMesh->GetStaticMesh()->GetBoundingBox();
			const FTransform Destination(Rotation, Center - Bounds.Origin, Item->GetActorScale3D());
			bool bSupported = true;
			FCollisionQueryParams SurfaceParams(SCENE_QUERY_STAT(CarryStackSupport), false);
			for (int32 ProbeIndex = 0; ProbeIndex < 5; ++ProbeIndex)
			{
				FVector Point = Local.GetCenter();
				if (ProbeIndex < 4)
				{
					Point.X += ((ProbeIndex & 1) ? 1.0f : -1.0f) * Local.GetExtent().X * 0.5f;
					Point.Y += ((ProbeIndex & 2) ? 1.0f : -1.0f) * Local.GetExtent().Y * 0.5f;
				}
				Point = Destination.TransformPosition(Point);
				Point.Z = Base.Max.Z + 3.0f;
				FHitResult Hit;
				if (!Support->ItemMesh->LineTraceComponent(Hit, Point, Point - FVector::UpVector * 8.0f, SurfaceParams)
					|| Hit.ImpactNormal.Z < 0.7f)
				{
					bSupported = false;
					break;
				}
			}
			if (bSupported && LeavesExit(Item, Origin, Carrier, FBox(Center - Bounds.BoxExtent, Center + Bounds.BoxExtent), Trace))
			{
				OutTransform = Destination;
				return true;
			}
		}
		return false;
	}

	//가까운 바닥, 3m 안의 받침, 최대 6m 바닥 순으로 찾음. 물리 낙하로 전환하지 않음.
	bool FindGroundPlacement(AYKBaseItem* Item, const FVector& Origin, const FVector& Forward,
		const AActor* Carrier, FTransform& OutTransform)
	{
		FCarryPlacementTrace Trace;
		UWorld* World = Item->GetWorld();
		const FRotator Rotation(0.0f, Forward.Rotation().Yaw, 0.0f);
		const FTransform AtOrigin(Rotation, FVector::ZeroVector, Item->GetActorScale3D());
		const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(AtOrigin);
		FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(CarryFloor), false, Carrier);
		FCollisionQueryParams SpaceParams(SCENE_QUERY_STAT(CarrySpace), false);
		SpaceParams.AddIgnoredActor(Item);
		if (Carrier)
		{
			SpaceParams.AddIgnoredActor(Carrier);
		}
		//상호작용 구체나 다른 운반물 위를 바닥으로 선택하지 않음
		for (TActorIterator<AYKBaseItem> It(World); It; ++It)
		{
			FloorParams.AddIgnoredActor(*It);
		}
		//기존 50cm 간격의 세 원 사이에 있던 빈 공간도 검사하고, 큰 의자 세 개를 놓을 여유를 확보함.
		for (int32 Ring = 1; Ring <= 24; ++Ring)
		{
			if (Ring == 13 && FindStackPlacement(Item, Origin, Carrier, OutTransform, Trace))
			{
				Trace.Report(Item, Origin, true);
				return true;
			}
			const float Radius = Ring * 25.0f;
			for (int32 Direction = 0; Direction < 32; ++Direction)
			{
				const FVector Offset = Forward.RotateAngleAxis(Direction * 11.25f, FVector::UpVector) * Radius;
				const FVector Start = Origin + Offset;
				FHitResult Floor;
				FHitResult Path;
				if (World->LineTraceSingleByChannel(Path, Origin, Start, ECC_Visibility, FloorParams))
				{
					Trace.Reject(TEXT("Path"), &Path);
					continue;
				}
				if (!World->LineTraceSingleByChannel(Floor, Start, Start - FVector::UpVector * AirDropTraceDepth, ECC_Visibility, FloorParams) ||
					Floor.ImpactNormal.Z < 0.7f)
				{
					Trace.Reject(TEXT("Floor"));
					continue;
				}
				const FVector Center = Floor.ImpactPoint + FVector::UpVector * (Bounds.BoxExtent.Z + DropFloorClearance);
				if (IntersectsWorldItem(Item, FBox(Center - Bounds.BoxExtent, Center + Bounds.BoxExtent)) ||
					World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
					FCollisionShape::MakeBox(Bounds.BoxExtent), SpaceParams))
				{
					Trace.Reject(TEXT("PlacementOverlap"));
					continue;
				}
				//중심만 바닥에 걸친 채 절벽이나 계단 위에 떠 있는 배치를 막음
				bool bSupported = true;
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					const FVector Edge((Corner & 1) ? Bounds.BoxExtent.X : -Bounds.BoxExtent.X,
						(Corner & 2) ? Bounds.BoxExtent.Y : -Bounds.BoxExtent.Y, 0.0f);
					const FVector Probe = Floor.ImpactPoint + Edge * 0.9f + FVector::UpVector * 10.0f;
					FHitResult Support;
					if (!World->LineTraceSingleByChannel(Support, Probe, Probe - FVector::UpVector * 25.0f, ECC_Visibility, FloorParams) ||
						Support.ImpactNormal.Z < 0.7f)
					{
						bSupported = false;
						break;
					}
				}
				if (!bSupported)
				{
					Trace.Reject(TEXT("FloorSupport"));
				}
				if (bSupported && LeavesExit(Item, Origin, Carrier, FBox(Center - Bounds.BoxExtent, Center + Bounds.BoxExtent), Trace))
				{
					OutTransform = FTransform(Rotation, Center - Bounds.Origin, Item->GetActorScale3D());
					Trace.Report(Item, Origin, true);
					return true;
				}
			}
		}
		Trace.Report(Item, Origin, false);
		return false;
	}

	//캐릭터가 제거돼도 아이템이 살아 있는 동안 배치를 재시도함
	void RecoverDetachedItem(AYKBaseItem* Item, FVector Origin, FVector Forward)
	{
		if (!IsValid(Item) || Item->ItemState != EYKItemState::Carried || Item->GetAttachParentActor())
		{
			return;
		}
		FTransform Destination;
		if (!FindGroundPlacement(Item, Origin, Forward, nullptr, Destination))
		{
			FTimerHandle Retry;
			Item->GetWorldTimerManager().SetTimer(Retry, FTimerDelegate::CreateWeakLambda(Item, [Item, Origin, Forward]()
			{
				RecoverDetachedItem(Item, Origin, Forward);
			}), 0.5f, false);
			return;
		}
		Item->SetActorTransform(Destination, false, nullptr, ETeleportType::TeleportPhysics);
		Item->DropItem();
		Item->ForceNetUpdate();
		Item->InteractionCollision->UpdateOverlaps();
		for (TActorIterator<AYKStealDepositPoint> It(Item->GetWorld()); It; ++It)
		{
			It->TryScoreItemIfOverlapping(Item);
		}
	}

	//후보 선택과 부착 직전에 같은 기준을 사용함. 물리로 떨어지는 중인 아이템은 멈춘 뒤에 주움
	bool IsPickupEligible(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->CanBePickedUp() && IsValid(Item->ItemMesh)
			&& IsValid(Item->ItemMesh->GetStaticMesh()) && Item->ItemMesh->Mobility == EComponentMobility::Movable
			&& !Item->GetAttachParentActor() && !Item->ItemMesh->IsSimulatingPhysics() && !FindItemAbove(Item);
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
		World->GetTimerManager().ClearTimer(PendingDropTimer);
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

	if (AActor* Owner = GetOwner())
	{
		GetWorld()->GetTimerManager().ClearTimer(PendingDropTimer);
		for (const auto& Saved : SavedCarryCollision)
		{
			if (Saved.Key.IsValid())
			{
				Saved.Key->ItemMesh->SetCollisionEnabled(Saved.Value);
			}
		}
		SavedCarryCollision.Empty();
		if (Owner->HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			for (AYKBaseItem* Item : PendingDrops)
			{
				if (IsValid(Item))
				{
					const FTransform* Anchor = PendingDropOrigins.Find(Item);
					RecoverDetachedItem(Item, Anchor ? Anchor->GetLocation() : Owner->GetActorLocation(),
						Anchor ? Anchor->GetRotation().GetForwardVector().GetSafeNormal2D() : Owner->GetActorForwardVector().GetSafeNormal2D());
				}
			}
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UYKCarryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UYKCarryComponent, CarriedItems);
	DOREPLIFETIME(UYKCarryComponent, PendingDrops);
	//진행률은 줍는 본인 화면에만 그림
	DOREPLIFETIME_CONDITION(UYKCarryComponent, PickupProgress, COND_OwnerOnly);
}

AYKBaseItem* UYKCarryComponent::GetCarriedItem() const
{
	if (CarriedItems.IsEmpty() || PendingDrops.Contains(CarriedItems.Last().Get()))
	{
		return nullptr;
	}
	return CarriedItems.Last().Get();
}

bool UYKCarryComponent::IsCarrying() const
{
	return !CarriedItems.IsEmpty();
}

int32 UYKCarryComponent::GetCarriedWeight() const
{
	//지상 이동과 벽점프에는 무기를 제외한 운반물의 무게만 합산함
	int32 TotalWeight = 0;
	for (const AYKBaseItem* Item : CarriedItems)
	{
		if (IsValid(Item) && !Item->IsA<AYKBaseWeapon>())
		{
			TotalWeight += FMath::Max(0, Item->ItemWeight);
		}
	}
	return TotalWeight;
}

float UYKCarryComponent::GetGroundSpeedMultiplier() const
{
	return FMath::Max(CarryMinSpeedMultiplier, 1.0f - GetCarriedWeight() * CarrySpeedLossPerWeight);
}

bool UYKCarryComponent::CanCarry(const AYKBaseItem* Item) const
{
	if (!IsValid(Item) || CarriedItems.Contains(Item) || !PendingDrops.IsEmpty())
	{
		return false;
	}

	//무기는 단독으로만 들고, 무기를 든 동안에는 다른 아이템을 들 수 없음
	const AYKBaseItem* Last = GetCarriedItem();
	if (Item->IsA<AYKBaseWeapon>() || (Last && Last->IsA<AYKBaseWeapon>()))
	{
		return CarriedItems.IsEmpty();
	}
	return CarriedItems.Num() < MaxCarryCount;
}

FName UYKCarryComponent::GetCarrySocketName(const AYKBaseItem* Item) const
{
	const AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item);
	if (!IsValid(Weapon))
	{
		//금괴는 항상 머리 위에 쌓음. 나머지는 머리가 비어 있으면 머리, 그다음 왼쪽·오른쪽 옆구리 순서로 붙임
		static const FName GoldItemId(TEXT("금괴"));
		static const FName LeftSocket(TEXT("Carry_Left"));
		static const FName RightSocket(TEXT("Carry_Right"));
		const auto IsGold = [](const AYKBaseItem* Candidate) { return IsValid(Candidate) && Candidate->ItemID == GoldItemId; };
		if (IsGold(Item))
		{
			return CarrySocketName;
		}

		bool bGoldOnHead = false;
		int32 Order = INDEX_NONE;
		int32 OtherCount = 0;
		for (const AYKBaseItem* Carried : CarriedItems)
		{
			if (!IsValid(Carried) || PendingDrops.Contains(Carried) || Carried->IsA<AYKBaseWeapon>())
			{
				continue;
			}
			if (IsGold(Carried))
			{
				bGoldOnHead = true;
				continue;
			}
			if (Carried == Item)
			{
				Order = OtherCount;
			}
			++OtherCount;
		}
		//아직 들지 않은 아이템은 마지막 순서로 봄
		if (Order == INDEX_NONE)
		{
			Order = OtherCount;
		}

		TArray<FName, TInlineAllocator<3>> Slots;
		if (!bGoldOnHead)
		{
			Slots.Add(CarrySocketName);
		}
		if (HasCarrySocket(LeftSocket))
		{
			Slots.Add(LeftSocket);
		}
		if (HasCarrySocket(RightSocket))
		{
			Slots.Add(RightSocket);
		}
		//옆구리 소켓이 없는 메시에서는 예전처럼 머리 위에 쌓음
		return Slots.IsValidIndex(Order) ? Slots[Order] : CarrySocketName;
	}

	//무기 BP에서 정한 전용 소켓이 캐릭터 메시에 있으면 먼저 씀
	if (HasCarrySocket(Weapon->GetHandSocketName()))
	{
		return Weapon->GetHandSocketName();
	}

	//아이템 표의 행 이름과 스켈레톤에서 조정한 무기별 손 소켓을 연결함
	static const TMap<FName, FName> GripSockets = {
		{ TEXT("얼음총"), TEXT("Weapon_Ranged_IceGun") },
		{ TEXT("전기총"), TEXT("Weapon_Ranged_StunGun") },
		{ TEXT("트럼펫"), TEXT("Weapon_Ranged_Trumpet") },
		{ TEXT("빠따"), TEXT("Weapon_Melee_Bat") },
		{ TEXT("프라이팬"), TEXT("Weapon_Melee_Pan") },
		{ TEXT("뿅망치"), TEXT("Weapon_Melee_ToyHammer") },
		{ TEXT("나무숟가락"), TEXT("Weapon_Melee_WoodSpoon") },
	};
	const FName* GripSocket = GripSockets.Find(Weapon->ItemID);
	if (GripSocket && HasCarrySocket(*GripSocket))
	{
		return *GripSocket;
	}

	//무기별 소켓이 없으면 기존 근접·원거리 공통 소켓을 확인함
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
			if (const ECollisionEnabled::Type* Saved = SavedCarryCollision.Find(Item))
			{
				Item->ItemMesh->SetCollisionEnabled(*Saved);
				SavedCarryCollision.Remove(Item);
			}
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
			//서버의 획득과 클라이언트의 운반 목록 복제 모두에서 남은 테두리를 즉시 해제함.
			Item->SetOutlineEnabled(false);
			Character->MoveIgnoreActorAdd(Item);
			if (IsValid(Item->ItemMesh))
			{
				if (!SavedCarryCollision.Contains(Item))
				{
					SavedCarryCollision.Add(Item, Item->ItemMesh->GetCollisionEnabled());
				}
				Item->ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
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
	return !PickupProgress.bUse && Character && IsPickupEligible(Item)
		&& IsStackInRange(Item, Character) && CanCarry(Item);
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
		//줍던 중 취소되면 이유를 줍던 사람 화면에 알려 줌
		if (!PickupProgress.bUse && IsValid(Item))
		{
			if (AYKPlayerCharacter* Picker = Cast<AYKPlayerCharacter>(GetOwner()))
			{
				Picker->ClientShowNotice(Item->ItemState == EYKItemState::Carried
					? NSLOCTEXT("YKCarry", "TakenByOther", "다른 플레이어가 먼저 주웠습니다")
					: NSLOCTEXT("YKCarry", "PickupTooFar", "너무 멀어져 줍기가 취소되었습니다"));
			}
		}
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
	if (!Player || Index == INDEX_NONE || PendingDrops.Contains(Item))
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

AYKBaseItem* UYKCarryComponent::FindPickupCandidate(bool bIgnoreCapacity) const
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
		if (!IsWorldItem(Item) || !IsValid(Item->InteractionCollision) ||
			!Item->InteractionCollision->IsOverlappingComponent(Capsule))
		{
			continue;
		}

		const double DistanceSq = FVector::DistSquared(Character->GetActorLocation(), Item->InteractionCollision->GetComponentLocation());
		AYKBaseItem* Top = StackTop(Item);
		const bool bCarryable = bIgnoreCapacity ? (IsValid(Top) && !CarriedItems.Contains(Top)) : CanCarry(Top);
		if (IsPickupEligible(Top) && bCarryable && DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			Candidate = Top;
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
	if (!IsPickupEligible(Item) || !IsStackInRange(Item, Character) || !HasCarrySocket(SocketName))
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
	//금괴를 들면 머리에 있던 다른 아이템이 옆구리로 옮겨 가므로 전체 배치를 다시 맞춤
	ReattachCarriedItems();
	CommitCarriedItems(PreviousItems);

	return true;
}

bool UYKCarryComponent::AttachToCarrySocket(AYKBaseItem* Item, FName SocketName) const
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character || !IsValid(Item) || !IsValid(Item->ItemMesh->GetStaticMesh()))
	{
		return false;
	}

	//주울 당시 회전을 버리고 소켓 기준으로 항상 같은 자세를 사용함.
	const bool bWeapon = Item->IsA<AYKBaseWeapon>();
	const FAttachmentTransformRules CarryRules(EAttachmentRule::SnapToTarget,
		EAttachmentRule::SnapToTarget, EAttachmentRule::KeepWorld, false);
	if (!Item->AttachToComponent(Character->GetMesh(), CarryRules, SocketName))
	{
		return false;
	}

	if (!bWeapon)
	{
		//메시 피벗 대신 현재 자세에서의 밑면 중앙을 소켓에 맞춤
		const FBox LocalBounds = Item->ItemMesh->GetStaticMesh()->GetBoundingBox();
		const FVector LocalBottom(LocalBounds.GetCenter().X, LocalBounds.GetCenter().Y, LocalBounds.Min.Z);
		const FVector BottomCenter = Item->GetActorTransform().TransformPosition(LocalBottom);
		FVector SocketLocation = Character->GetMesh()->GetSocketLocation(SocketName);
		//현재 소켓의 위쪽 축을 기준으로 이전 아이템들의 실제 높이를 누적함
		const FTransform SocketTransform = Character->GetMesh()->GetSocketTransform(SocketName);
		const FVector StackUp = SocketTransform.GetUnitAxis(EAxis::Z);
		for (const AYKBaseItem* Previous : CarriedItems)
		{
			if (Previous == Item) break;
			//같은 소켓에 먼저 붙은 아이템만 높이를 쌓음
			if (IsValid(Previous) && GetCarrySocketName(Previous) == SocketName && IsValid(Previous->ItemMesh->GetStaticMesh()) && !PendingDrops.Contains(Previous))
			{
				const FBox PreviousBounds = Previous->ItemMesh->GetStaticMesh()->GetBoundingBox();
				SocketLocation += StackUp * (PreviousBounds.GetSize().Z * FMath::Abs(Previous->GetActorScale3D().Z) + CarryStackGap);
			}
		}
		Item->AddActorWorldOffset(SocketLocation - BottomCenter, false, nullptr, ETeleportType::TeleportPhysics);
	}
	return true;
}

void UYKCarryComponent::ReattachCarriedItems()
{
	for (AYKBaseItem* Item : CarriedItems)
	{
		const FName SocketName = GetCarrySocketName(Item);
		if (IsValid(Item) && !PendingDrops.Contains(Item))
		{
			AttachToCarrySocket(Item, SocketName);
			Item->ForceNetUpdate();
		}
	}
}

bool UYKCarryComponent::FindCarriedItemPlacement(AYKBaseItem* Item, FTransform& OutTransform) const
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return false;
	}

	const FVector CurrentLocation = Character->GetActorLocation();
	const FTransform* Anchor = PendingDropOrigins.Find(Item);
	if (Anchor)
	{
		//처음 떨어뜨린 위치를 우선하고, 거기가 계속 막히면 착지한 위치에서 복구함.
		if (FindGroundPlacement(Item, Anchor->GetLocation(), Anchor->GetRotation().GetForwardVector().GetSafeNormal2D(),
			Character, OutTransform))
		{
			return true;
		}
		const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		if (!Movement || !Movement->IsMovingOnGround() || Anchor->GetLocation().Equals(CurrentLocation, 10.0))
		{
			return false;
		}
	}
	return FindGroundPlacement(Item, CurrentLocation, Character->GetActorForwardVector().GetSafeNormal2D(), Character, OutTransform);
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
		//배치 대기도 직접 조작 대상으로 삼고, 이동할 수 있었다면 현재 위치에서 다시 놓음.
		AYKBaseItem* Item = CarriedItems.Last().Get();
		PendingDropOrigins.Remove(Item);
		const bool bReleased = ReleaseItem(Item, Reason);
		if (!bReleased && PendingDrops.Contains(Item))
		{
			PendingDropOrigins.Add(Item, Character->GetActorTransform());
		}
		return bReleased;
	}

	//정리와 쓰러짐은 나중에 든 것부터 모두 놓음
	bool bReleased = false;
	for (int32 Index = CarriedItems.Num() - 1; Index >= 0; --Index)
	{
		bReleased |= ReleaseItem(CarriedItems[Index], Reason);
	}
	return bReleased;
}

void UYKCarryComponent::RetryPendingDrops()
{
	const TArray<AYKBaseItem*> Items(PendingDrops);
	for (AYKBaseItem* Item : Items)
	{
		if (!IsValid(Item) || Item->ItemState != EYKItemState::Carried)
		{
			const TArray<AYKBaseItem*> PreviousItems(CarriedItems);
			PendingDrops.Remove(Item);
			PendingDropOrigins.Remove(Item);
			CarriedItems.RemoveAll([&Item](const TObjectPtr<AYKBaseItem>& Carried)
			{
				return !IsValid(Carried) || Carried == Item;
			});
			CommitCarriedItems(PreviousItems);
			continue;
		}
		ReleaseItem(Item, EYKItemReleaseReason::Ragdoll);
	}
	if (PendingDrops.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(PendingDropTimer);
	}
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
	if ((Item->GetAttachParentActor() == Character || PendingDrops.Contains(Item)) && Item->ItemState == EYKItemState::Carried)
	{
		FTransform Destination = Item->GetActorTransform();
		if (!FindCarriedItemPlacement(Item, Destination))
		{
			if (Reason == EYKItemReleaseReason::Place)
			{
				return false;
			}
			//강제 드롭은 소켓에서 떼되 운반 목록과 상태를 유지해 유실·중복 줍기를 막음
			if (!PendingDrops.Contains(Item))
			{
				Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
				PendingDrops.AddUnique(Item);
				PendingDropOrigins.Add(Item, Character->GetActorTransform());
				Character->ForceNetUpdate();
				Item->ForceNetUpdate();
				UE_LOG(LogTemp, Warning, TEXT("[ItemCarry] Placement pending: %s"), *Item->GetName());
			}
			FTimerManager& Timers = GetWorld()->GetTimerManager();
		if (!Timers.TimerExists(PendingDropTimer))
		{
			Timers.SetTimer(PendingDropTimer, this, &UYKCarryComponent::RetryPendingDrops, 0.25f, true);
		}
			return false;
		}

		if (!Item->DropItem())
		{
			return false;
		}

		Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		//무기를 포함해 속도·중력을 주지 않고 확정한 바닥 위치에 배치함
		Item->SetActorTransform(Destination, false, nullptr, ETeleportType::TeleportPhysics);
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
	const int32 RemovedIndex = CarriedItems.IndexOfByKey(Item);
	CarriedItems.Remove(Item);
	PendingDrops.Remove(Item);
	PendingDropOrigins.Remove(Item);
	if (RemovedIndex < CarriedItems.Num())
	{
		ReattachCarriedItems();
	}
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
	const int32 RemovedIndex = CarriedItems.IndexOfByKey(Item);
	CarriedItems.Remove(Item);
	if (RemovedIndex < CarriedItems.Num())
	{
		ReattachCarriedItems();
	}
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
	const int32 RemovedIndex = CarriedItems.IndexOfByKey(Item);
	CarriedItems.Remove(Item);
	PendingDrops.Remove(Item);
	PendingDropOrigins.Remove(Item);
	if (RemovedIndex < CarriedItems.Num())
	{
		ReattachCarriedItems();
	}
	CommitCarriedItems(PreviousItems);

	// 점수로 반환할 가치 저장
	OutItemValue = ItemValue;

	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
//실제 맵을 저장하지 않는 독립 물리 월드. 벽 옆의 정상 캡슐을 배치 불가로 오인하는 회귀를 검사함.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYKCarryCornerPlacementTest, "Yoink.Carry.CornerPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FYKCarryCornerPlacementTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	auto AddWall = [World](const FVector& Center, const FVector& Extent)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Actor->SetActorLocation(Center);
	};
	AddWall(FVector(0, 0, -10), FVector(1000, 1000, 10));
	AddWall(FVector(-50, 0, 200), FVector(10, 1000, 200));
	AddWall(FVector(0, -50, 200), FVector(1000, 10, 200));
	ACharacter* Carrier = World->SpawnActor<ACharacter>();
	Carrier->GetCapsuleComponent()->SetCapsuleSize(34.0f, 88.0f);
	Carrier->SetActorLocation(FVector(0, 0, 90));
	AYKBaseItem* Item = World->SpawnActor<AYKBaseItem>();
	Item->ItemMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Item->ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Item->SetActorLocation(FVector(0, 0, 500));
	Item->SetActorScale3D(FVector(0.6f, 0.65f, 1.0f));
	FTransform Destination;
	TestTrue(TEXT("A standing capsule fits beside the two walls"),
		!World->OverlapBlockingTestByChannel(Carrier->GetActorLocation(), FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(34.0f, 86.0f), FCollisionQueryParams(NAME_None, false, Carrier)));
	TArray<AYKBaseItem*> PlacedItems;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (Index > 0)
		{
			Item = World->SpawnActor<AYKBaseItem>();
			Item->ItemMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Item->ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Item->SetActorLocation(FVector(0, 0, 500));
			Item->SetActorScale3D(FVector(0.6f, 0.65f, 1.0f));
		}
		if (TestTrue(FString::Printf(TEXT("Corner placement %d succeeds"), Index + 1),
			FindGroundPlacement(Item, Carrier->GetActorLocation(), FVector::ForwardVector, Carrier, Destination)))
		{
			Item->SetActorTransform(Destination);
			Item->ItemState = EYKItemState::Dropped;
			for (const AYKBaseItem* Previous : PlacedItems)
			{
				TestFalse(TEXT("Placed items do not overlap"), ItemBox(Item).Intersect(ItemBox(Previous)));
			}
			PlacedItems.Add(Item);
		}
	}
	FCarryPlacementTrace Trace;
	TestFalse(TEXT("A placement overlapping the carrier must be rejected"),
		LeavesExit(Item, Carrier->GetActorLocation(), Carrier, FBox(FVector(-20, -20, 0), FVector(20, 20, 100)), Trace));
	AddWall(FVector(50, 0, 200), FVector(10, 1000, 200));
	AddWall(FVector(0, 50, 200), FVector(1000, 10, 200));
	TestFalse(TEXT("A genuinely closed exit is still rejected"),
		LeavesExit(Item, Carrier->GetActorLocation(), Carrier, FBox(FVector(300, 300, 0), FVector(360, 365, 100)), Trace));
	World->DestroyWorld(false);
	return true;
}
#endif
