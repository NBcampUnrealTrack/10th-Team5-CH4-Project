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
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "TimerManager.h"

namespace
{
	bool CanPlayItemPushMontage(const UAnimMontage* Montage)
	{
		return IsValid(Montage) && !Montage->HasRootMotion()
			&& Montage->GetPlayLength() > KINDA_SMALL_NUMBER && Montage->RateScale > KINDA_SMALL_NUMBER;
	}

	bool CanPushItem(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->HasAuthority() && IsValid(Item->ItemMesh)
			&& Item->GetRootComponent() == Item->ItemMesh.Get() && !Item->GetAttachParentActor()
			&& Item->ItemMesh->Mobility == EComponentMobility::Movable && !Item->ItemMesh->IsSimulatingPhysics()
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

	bool IsItemPushPathClear(AYKBaseItem* Item, const FVector& Target, const AActor* Police)
	{
		FComponentQueryParams Params(SCENE_QUERY_STAT(PoliceItemPush), Item);
		Params.AddIgnoredActor(Police);
		TArray<FHitResult> Hits;
		Item->GetWorld()->ComponentSweepMulti(Hits, Item->ItemMesh, Item->GetActorLocation(), Target,
			Item->GetActorQuat(), Params);
		for (const FHitResult& Hit : Hits)
		{
			if (Hit.bBlockingHit)
			{
				return false;
			}
		}
		return !PushTouchesDeposit(Item, Target - Item->GetActorLocation(), Police);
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
		return false;
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Margin = FMath::Max(5.0f, Radius * 0.1f);
	const FVector Direction = (MoveDestination - GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PolicePushObstacle), false, this);
	FHitResult Obstacle;
	if (!GetWorld()->SweepSingleByChannel(Obstacle, GetActorLocation(), GetActorLocation() + Direction * (Radius * 0.5f + Margin),
		Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params,
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())) || !Obstacle.bBlockingHit || Obstacle.bStartPenetrating)
	{
		return false;
	}
	AYKBaseItem* Item = Cast<AYKBaseItem>(Obstacle.GetActor());
	if (!CanPushItem(Item) || Obstacle.GetComponent() != Item->ItemMesh.Get())
	{
		return false;
	}
	for (TActorIterator<AYKAIPoliceCharacter> It(GetWorld()); It; ++It)
	{
		//같은 물건을 경찰 둘이 서로 다른 방향으로 끌지 않게 함
		if (*It != this && It->IsPushingItem() && It->PushedItem.Get() == Item)
		{
			return false;
		}
	}

	const FBox Bounds = Item->ItemMesh->Bounds.GetBox();
	const FVector Extent = Bounds.GetExtent();
	if (Bounds.GetSize().Z > HalfHeight * 2.0f || FMath::Max(Extent.X, Extent.Y) * 2.0f > HalfHeight * 3.0f)
	{
		return false;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction);
	const float SideCenter = FVector::DotProduct(Bounds.GetCenter() - GetActorLocation(), Side);
	const float SideExtent = FMath::Abs(Side.X) * Extent.X + FMath::Abs(Side.Y) * Extent.Y;
	const float Offsets[] = {Radius + Margin + SideExtent - SideCenter, -Radius - Margin - SideExtent - SideCenter};
	const int32 FirstSide = FMath::Abs(Offsets[0]) <= FMath::Abs(Offsets[1]) ? 0 : 1;
	Params.AddIgnoredActor(Item);
	for (int32 Candidate = 0; Candidate < 2; ++Candidate)
	{
		const float Offset = Offsets[Candidate == 0 ? FirstSide : 1 - FirstSide];
		if (FMath::Abs(Offset) > Radius * 6.0f)
		{
			continue;
		}
		FVector Target = Item->GetActorLocation() + Side * Offset;
		const int32 FloorSamples = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Offset) / FMath::Max(10.0f, Radius * 0.5f)));
		bool bFloorSupported = true;
		for (int32 Sample = 1; Sample <= FloorSamples; ++Sample)
		{
			const FVector Probe = Bounds.GetCenter() + Side * Offset * (static_cast<float>(Sample) / FloorSamples);
			FHitResult Floor;
			//낭떠러지나 계단으로 밀어 떨어뜨리지 않고 같은 높이의 바닥만 사용함
			if (!GetWorld()->LineTraceSingleByChannel(Floor, Probe + FVector::UpVector * (Movement->MaxStepHeight + Margin),
				Probe - FVector::UpVector * (Extent.Z + Movement->MaxStepHeight + Margin), ECC_Visibility, Params)
				|| !Movement->IsWalkable(Floor) || Cast<AYKBaseItem>(Floor.GetActor()) || Cast<APawn>(Floor.GetActor())
				|| FMath::Abs(Floor.ImpactPoint.Z - Bounds.Min.Z) > FMath::Min(10.0f, Movement->MaxStepHeight))
			{
				bFloorSupported = false;
				break;
			}
			if (Sample == FloorSamples)
			{
				Target.Z += Floor.ImpactPoint.Z - Bounds.Min.Z + 2.0f;
			}
		}
		if (!bFloorSupported || !IsItemPushPathClear(Item, Target, this))
		{
			continue;
		}
		//실제 이동할 방향을 경찰의 오른쪽 축과 비교함
		UAnimMontage* Montage = FVector::DotProduct(Target - Item->GetActorLocation(), GetActorRightVector()) >= 0.0f
			? ItemPushRightMontage.Get() : ItemPushLeftMontage.Get();
		if (!CanPlayItemPushMontage(Montage))
		{
			continue;
		}
		PushedItem = Item;
		ItemPushStart = Item->GetActorLocation();
		ItemPushTarget = Target;
		ItemPushStartTime = GetWorld()->GetTimeSeconds();
		ItemPushDuration = FMath::Max(0.3f, Montage->GetPlayLength() / Montage->RateScale);
		SetLookingAround(false);
		GetWorldTimerManager().SetTimer(ItemPushTimer, this, &AYKAIPoliceCharacter::AdvanceItemPush, 0.02f, true);
		MC_PlayItemPush(Montage, ItemPushDuration);
		return true;
	}
	return false;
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
	const FVector Target = FMath::Lerp(ItemPushStart, ItemPushTarget, Alpha);
	if (!IsItemPushPathClear(Item, Target, this))
	{
		FinishItemPush();
		return;
	}
	UStaticMeshComponent* ItemMesh = Item->ItemMesh;
	const bool bWasIgnoringPolice = ItemMesh->GetMoveIgnoreActors().Contains(this);
	if (!bWasIgnoringPolice)
	{
		ItemMesh->IgnoreActorWhenMoving(this, true);
	}
	FHitResult Hit;
	Item->SetActorLocation(Target, true, &Hit);
	if (!bWasIgnoringPolice && IsValid(ItemMesh))
	{
		ItemMesh->IgnoreActorWhenMoving(this, false);
	}
	if (IsValid(Item))
	{
		Item->ForceNetUpdate();
	}
	//중간에 막힌 위치는 유지하고 물건을 처음 자리로 되돌리지 않음
	if (Hit.bBlockingHit || Alpha >= 1.0f || !CanPushItem(Item))
	{
		FinishItemPush();
	}
}

void AYKAIPoliceCharacter::FinishItemPush()
{
	const bool bWasPushing = IsPushingItem();
	GetWorldTimerManager().ClearTimer(ItemPushTimer);
	PushedItem.Reset();
	if (bWasPushing && HasAuthority())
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
