#include "AI/Police/YKAIPoliceCharacter.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "Item/YKBaseItem.h"
#include "Item/YKItemPhysics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "TimerManager.h"

namespace
{
	//확인용 로그임. 막혔는데 밀지 못한 이유를 남김
	bool LogPushFail(const AActor* Police, const TCHAR* Reason, const AActor* Target = nullptr)
	{
		//이동 중 자주 불려서 평소엔 안 보이게 Verbose로 둠. 볼 때는 콘솔에 log LogTemp Verbose
		UE_LOG(LogTemp, Verbose, TEXT("[PolicePush] %s fail=%s target=%s"), *GetNameSafe(Police), Reason, *GetNameSafe(Target));
		return false;
	}

	bool CanPlayItemPushMontage(const UAnimMontage* Montage)
	{
		return IsValid(Montage) && !Montage->HasRootMotion()
			&& Montage->GetPlayLength() > KINDA_SMALL_NUMBER && Montage->RateScale > KINDA_SMALL_NUMBER;
	}

	bool CanPushItem(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->HasAuthority() && IsValid(Item->ItemMesh)
			&& Item->GetRootComponent() == Item->ItemMesh.Get() && !Item->GetAttachParentActor()
			&& Item->ItemMesh->Mobility == EComponentMobility::Movable
			&& (Item->ItemState == EYKItemState::World || Item->ItemState == EYKItemState::Dropped);
	}

	bool PushTouchesDeposit(const AYKBaseItem* Item, const FVector& Delta, const AActor* Police)
	{
		FVector Origin, Extent;
		//줍기 구체도 포함해야 물건 메시가 닿기 전에 자동 입금되는 것을 막을 수 있음
		Item->GetActorBounds(true, Origin, Extent);
		FBox SweptBounds(Origin - Extent, Origin + Extent);
		SweptBounds += FBox(Origin + Delta - Extent, Origin + Delta + Extent);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PolicePushDeposit), false, Item);
		Params.AddIgnoredActor(Police);
		TArray<FOverlapResult> Overlaps;
		Item->GetWorld()->OverlapMultiByObjectType(Overlaps, SweptBounds.GetCenter(), FQuat::Identity,
			FCollisionObjectQueryParams::AllObjects, FCollisionShape::MakeBox(SweptBounds.GetExtent()), Params);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (Cast<AYKStealDepositPoint>(Overlap.GetActor()))
			{
				return true;
			}
		}
		return false;
	}

	float GetItemPushSpace(AYKBaseItem* Item, const FVector& Direction, float ProbeDistance,
		const AYKAIPoliceCharacter* Police)
	{
		FComponentQueryParams Params(SCENE_QUERY_STAT(PoliceItemPush), Item);
		Params.AddIgnoredActor(Police);
		TArray<FHitResult> Hits;
		Item->GetWorld()->ComponentSweepMulti(Hits, Item->ItemMesh, Item->GetActorLocation(),
			Item->GetActorLocation() + Direction * ProbeDistance,
			Item->GetActorQuat(), Params);
		const UCharacterMovementComponent* Movement = Police->GetCharacterMovement();
		float Space = ProbeDistance;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bBlockingHit)
			{
				continue;
			}
			const FVector Normal = Hit.bStartPenetrating ? Hit.Normal : Hit.ImpactNormal;
			//바닥 접촉과 겹친 벽에서 빠져나오는 방향은 옆 공간을 막지 않음
			if (Normal.Z >= Movement->GetWalkableFloorZ()
				|| (Hit.bStartPenetrating && FVector::DotProduct(Direction, Normal) >= -KINDA_SMALL_NUMBER))
			{
				continue;
			}
			Space = FMath::Min(Space, Hit.bStartPenetrating ? 0.0f : Hit.Time * ProbeDistance);
		}
		const FBox Bounds = Item->ItemMesh->Bounds.GetBox();
		const float FloorZ = Police->GetActorLocation().Z - Police->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(PolicePushFloor), false, Item);
		FloorParams.AddIgnoredActor(Police);
		const float SampleDistance = Space / 3.0f;
		for (int32 Sample = 1; Sample <= 3 && Space > KINDA_SMALL_NUMBER; ++Sample)
		{
			FVector Probe = Bounds.GetCenter() + Direction * SampleDistance * Sample;
			Probe.Z = FloorZ;
			FHitResult Floor;
			//낭떠러지로 밀어 떨어뜨리지 않고 한 계단 높이 안쪽의 바닥만 사용함. 계단 위에서도 밀 수 있게 MaxStepHeight까지 허용함
			//짧은 탐색 범위만 보므로 튕긴 뒤의 전체 궤적까지 보장하지 않음
			if (!Item->GetWorld()->LineTraceSingleByObjectType(Floor,
				Probe + FVector::UpVector * (Movement->MaxStepHeight + 5.0f),
				Probe - FVector::UpVector * (Movement->MaxStepHeight + 5.0f),
				FCollisionObjectQueryParams(ECC_WorldStatic), FloorParams)
				|| !Movement->IsWalkable(Floor) || Cast<AYKBaseItem>(Floor.GetActor()) || Cast<APawn>(Floor.GetActor())
				|| FMath::Abs(Floor.ImpactPoint.Z - FloorZ) > Movement->MaxStepHeight)
			{
				Space = SampleDistance * (Sample - 1);
				break;
			}
		}
		return PushTouchesDeposit(Item, Direction * Space, Police) ? -1.0f : Space;
	}
}

bool AYKAIPoliceCharacter::TryPushBlockingItem(const FVector& MoveDestination)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const AAIController* AIController = GetController<AAIController>();
	const UPathFollowingComponent* PathFollowing = AIController ? AIController->GetPathFollowingComponent() : nullptr;
	const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;
	if (!HasAuthority() || IsPushingItem() || IsAttacking() || !Movement->IsMovingOnGround()
		|| StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None
		|| !Path.IsValid() || !Path->IsValid() || !Path->IsUpToDate() || PathFollowing->HasStartedNavLinkMove())
	{
		return LogPushFail(this, TEXT("PoliceState"));
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Margin = FMath::Max(5.0f, Radius * 0.1f);
	const FVector Direction = (MoveDestination - GetActorLocation()).GetSafeNormal2D();
	const float FeetZ = GetActorLocation().Z - HalfHeight;
	if (Direction.IsNearlyZero())
	{
		return LogPushFail(this, TEXT("NoDirection"));
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PolicePushObstacle), false, this);
	Params.bFindInitialOverlaps = true;
	TArray<FHitResult> Obstacles;
	GetWorld()->SweepMultiByChannel(Obstacles, GetActorLocation(), GetActorLocation() + Direction * (Radius * 0.5f + Margin),
		Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params,
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
	AYKBaseItem* Item = nullptr;
	for (const FHitResult& Obstacle : Obstacles)
	{
		const FVector Normal = Obstacle.bStartPenetrating ? Obstacle.Normal : Obstacle.ImpactNormal;
		if (!Obstacle.bBlockingHit || Normal.Z >= Movement->GetWalkableFloorZ() || Movement->IsWalkable(Obstacle))
		{
			continue;
		}
		AYKBaseItem* Candidate = Cast<AYKBaseItem>(Obstacle.GetActor());
		if (!CanPushItem(Candidate) || Obstacle.GetComponent() != Candidate->ItemMesh.Get())
		{
			//계단 턱처럼 올라설 수 있는 낮은 물체는 건너뛰고 그 뒤의 아이템을 찾음
			if ((Obstacle.bStartPenetrating && FVector::DotProduct(Direction, Normal) >= -KINDA_SMALL_NUMBER)
				|| (!Candidate && Obstacle.ImpactPoint.Z - FeetZ <= Movement->MaxStepHeight))
			{
				continue;
			}
			return LogPushFail(this, Candidate ? TEXT("ItemNotPushable") : TEXT("BlockedByNonItem"), Obstacle.GetActor());
		}
		const FBox Bounds = Candidate->ItemMesh->Bounds.GetBox();
		const FVector Extent = Bounds.GetExtent();
		const float ForwardExtent = FMath::Abs(Direction.X) * Extent.X + FMath::Abs(Direction.Y) * Extent.Y;
		const float ForwardCenter = FVector::DotProduct(Bounds.GetCenter() - GetActorLocation(), Direction);
		if (ForwardCenter + ForwardExtent < Radius * 0.25f
			|| ForwardCenter - ForwardExtent > Radius * 1.5f + Margin)
		{
			continue;
		}
		FCollisionQueryParams SightParams = Params;
		SightParams.AddIgnoredActor(Candidate);
		FHitResult SightBlocker;
		if (GetWorld()->LineTraceSingleByChannel(SightBlocker, GetActorLocation(), Bounds.GetCenter(),
			Capsule->GetCollisionObjectType(), SightParams,
			FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())))
		{
			continue;
		}
		Item = Candidate;
		break;
	}
	if (!Item || Item->ItemMesh->IsSimulatingPhysics())
	{
		return LogPushFail(this, Item ? TEXT("ItemSimulating") : TEXT("NoItemInFront"), Item);
	}
	for (TActorIterator<AYKAIPoliceCharacter> It(GetWorld()); It; ++It)
	{
		//같은 물건을 경찰 둘이 서로 다른 방향으로 끌지 않게 함
		if (*It != this && It->IsPushingItem() && It->PushedItem.Get() == Item)
		{
			return LogPushFail(this, TEXT("OtherPolicePushing"), Item);
		}
	}

	const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction);
	const float ProbeDistance = FMath::Max(100.0f, Radius * 4.0f);
	const float PositiveSpace = GetItemPushSpace(Item, Side, ProbeDistance, this);
	const float NegativeSpace = GetItemPushSpace(Item, -Side, ProbeDistance, this);
	if (FMath::Max(PositiveSpace, NegativeSpace) <= KINDA_SMALL_NUMBER)
	{
		return LogPushFail(this, TEXT("NoSideSpace"), Item);
	}
	const FVector PushDirection = PositiveSpace >= NegativeSpace ? Side : -Side;
	//실제 이동할 방향을 경찰의 오른쪽 축과 비교함
	UAnimMontage* Montage = FVector::DotProduct(PushDirection, GetActorRightVector()) >= 0.0f
		? ItemPushRightMontage.Get() : ItemPushLeftMontage.Get();
	if (!CanPlayItemPushMontage(Montage))
	{
		return LogPushFail(this, TEXT("NoPushMontage"), Item);
	}
	PushedItem = Item;
	ItemPushDirection = PushDirection;
	bItemPushImpulseApplied = false;
	ItemPushStartTime = GetWorld()->GetTimeSeconds();
	//쫓는 속도에 맞게 팔 모션을 짧게 빨리 틂. 경찰은 그동안에도 계속 걸음
	ItemPushDuration = 0.4f;
	SetLookingAround(false);
	UE_LOG(LogTemp, Log, TEXT("[PolicePush] %s push=%s"), *GetName(), *Item->GetName());
	GetWorldTimerManager().SetTimer(ItemPushTimer, this, &AYKAIPoliceCharacter::AdvanceItemPush, 0.02f, true);
	MC_PlayItemPush(Montage, ItemPushDuration);
	return true;
}

void AYKAIPoliceCharacter::AdvanceItemPush()
{
	AYKBaseItem* Item = PushedItem.Get();
	if (!HasAuthority() || !GetController() || IsAttacking() || !GetCharacterMovement()->IsMovingOnGround()
		|| StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None || !CanPushItem(Item))
	{
		FinishItemPush();
		return;
	}
	const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - ItemPushStartTime) / ItemPushDuration, 0.0f, 1.0f);
	//팔이 뻗어 닿는 순간에 맞춰 침
	if (!bItemPushImpulseApplied && Alpha >= 0.6f)
	{
		bItemPushImpulseApplied = true;
		//질량 대신 속도 변화를 한 번 주고 이후 이동과 충돌은 물리에 맡김
		//덩치에 맞게 세게 쳐냄. 단위는 cm/s 속도 변화임
		if (!YKItemPhysics::ApplyImpulse(Item, ItemPushDirection * 1500.0f))
		{
			FinishItemPush();
			return;
		}
		//친 뒤에는 모션이 끝나길 기다리지 않고 바로 다시 걸음
		FinishItemPush(false);
		return;
	}
	//중간에 막힌 위치는 유지하고 물건을 처음 자리로 되돌리지 않음
	if (Alpha >= 1.0f)
	{
		FinishItemPush();
	}
}

void AYKAIPoliceCharacter::FinishItemPush(bool bStopMontage)
{
	const bool bWasPushing = IsPushingItem();
	GetWorldTimerManager().ClearTimer(ItemPushTimer);
	PushedItem.Reset();
	ItemPushDirection = FVector::ZeroVector;
	bItemPushImpulseApplied = false;
	if (bWasPushing && HasAuthority() && bStopMontage)
	{
		MC_StopItemPush();
	}
}

void AYKAIPoliceCharacter::MC_PlayItemPush_Implementation(UAnimMontage* Montage, float Duration)
{
	if (GetNetMode() == NM_DedicatedServer || !CanPlayItemPushMontage(Montage) || Duration <= 0.0f)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		//밀기 전용 모션만 틀고 타격 판정과 돌진은 시작하지 않음
		const float PlayRate = Montage->GetPlayLength() / (Duration * Montage->RateScale);
		AnimInstance->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, 0.0f, false);
	}
}

void AYKAIPoliceCharacter::MC_StopItemPush_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		UAnimMontage* Montages[] = {ItemPushLeftMontage.Get(), ItemPushRightMontage.Get()};
		for (UAnimMontage* Montage : Montages)
		{
			if (Montage)
			{
				AnimInstance->Montage_Stop(0.1f, Montage);
			}
		}
	}
}

void AYKAIPoliceCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FinishItemPush();
	Super::EndPlay(EndPlayReason);
}

void AYKAIPoliceCharacter::UnPossessed()
{
	FinishItemPush();
	Super::UnPossessed();
}
