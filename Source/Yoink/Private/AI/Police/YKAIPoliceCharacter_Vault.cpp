#include "AI/Police/YKAIPoliceCharacter.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Item/YKBaseItem.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
	const FName ItemVaultMotionName(TEXT("PoliceItemVault"));
}

bool AYKAIPoliceCharacter::TryVaultItem(const FVector& MoveDestination)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	AAIController* AIController = GetController<AAIController>();
	const UPathFollowingComponent* PathFollowing = AIController ? AIController->GetPathFollowingComponent() : nullptr;
	const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;
	if (!HasAuthority() || IsVaulting() || IsAttacking() || !Movement->IsMovingOnGround()
		|| StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None
		|| !Path.IsValid() || !Path->IsValid() || !Path->IsUpToDate() || PathFollowing->HasStartedNavLinkMove())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Start = GetActorLocation();
	const FVector Direction = (MoveDestination - Start).GetSafeNormal2D();
	const float GoalDistance = FVector::Dist2D(Start, MoveDestination);
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Clearance = FMath::Max(6.0f, Radius * 0.15f);
	const FVector Feet = Start - FVector::UpVector * HalfHeight;
	if (Direction.IsNearlyZero())
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PoliceItemVault), false, this);
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const FQuat Rotation = Capsule->GetComponentQuat();
	FHitResult Obstacle;
	if (!GetWorld()->SweepSingleByChannel(Obstacle, Start, Start + Direction * (Radius * 0.5f + Clearance),
		Rotation, Channel, Shape, Params, Responses) || !Obstacle.bBlockingHit || Obstacle.bStartPenetrating)
	{
		return false;
	}

	const AYKBaseItem* Item = Cast<AYKBaseItem>(Obstacle.GetActor());
	if (!Item || Obstacle.GetComponent() != Item->ItemMesh.Get() || Item->ItemState == EYKItemState::Carried)
	{
		return false;
	}

	const FBox Bounds = Item->ItemMesh->Bounds.GetBox();
	const FVector Extent = Bounds.GetExtent();
	const float TopHeight = Bounds.Max.Z - Feet.Z;
	const float ProjectedExtent = FMath::Abs(Direction.X) * Extent.X + FMath::Abs(Direction.Y) * Extent.Y;
	const float LandingDistance = FVector::DotProduct(Bounds.GetCenter() - Start, Direction)
		+ ProjectedExtent + Radius + Clearance;
	//커다란 물체와 경로의 다음 모서리를 넘어가는 이동은 거절함
	if (TopHeight <= 0.0f || TopHeight > HalfHeight * 1.5f || ProjectedExtent * 2.0f > Radius * 4.0f
		|| LandingDistance <= 0.0f || LandingDistance > Radius * 6.0f || LandingDistance > GoalDistance)
	{
		return false;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Path->GetNavigationDataUsed();
	FNavLocation LandingNav;
	if (!NavSys || !NavData || !NavSys->ProjectPointToNavigation(Feet + Direction * LandingDistance, LandingNav,
		FVector(Radius * 0.25f, Radius * 0.25f, Movement->MaxStepHeight + Clearance), NavData)
		|| !Path->ContainsNode(LandingNav.NodeRef))
	{
		return false;
	}

	FVector NavHit;
	//창문 너머처럼 바닥의 직선 이동이 끊긴 곳으로는 넘지 않음
	if (UNavigationSystemV1::NavigationRaycast(this, Feet, LandingNav.Location, NavHit, nullptr, AIController))
	{
		return false;
	}

	FHitResult Floor;
	const FVector FloorProbe = FVector::UpVector * (Movement->MaxStepHeight + Clearance);
	if (!GetWorld()->LineTraceSingleByChannel(Floor, LandingNav.Location + FloorProbe, LandingNav.Location - FloorProbe,
		Channel, Params, Responses) || Floor.bStartPenetrating || !Movement->IsWalkable(Floor)
		|| Cast<AYKBaseItem>(Floor.GetActor()) || FMath::Abs(Floor.ImpactPoint.Z - Feet.Z) > Movement->MaxStepHeight)
	{
		return false;
	}

	const FVector Landing(Floor.ImpactPoint.X, Floor.ImpactPoint.Y, Floor.ImpactPoint.Z + HalfHeight + 2.0f);
	if (FVector::DotProduct(Landing - Start, Direction) > GoalDistance
		|| GetWorld()->OverlapBlockingTestByChannel(Landing, Rotation, Channel, Shape, Params, Responses))
	{
		return false;
	}

	const float AboveItem = FMath::Max3(Start.Z, Landing.Z, Bounds.Max.Z + HalfHeight + Clearance);
	const FVector Points[] = {FVector(Start.X, Start.Y, AboveItem), FVector(Landing.X, Landing.Y, AboveItem), Landing};
	FVector SegmentStart = Start;
	for (const FVector& Point : Points)
	{
		FHitResult Hit;
		//아이템도 검사에서 빼지 않음. 몸을 먼저 올려야 맞닿은 의자를 통과하지 않음
		if (GetWorld()->SweepSingleByChannel(Hit, SegmentStart, Point, Rotation, Channel, Shape, Params, Responses))
		{
			return false;
		}
		SegmentStart = Point;
	}

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ItemVaultPoints); ++Index)
	{
		ItemVaultPoints[Index] = Points[Index];
	}
	ItemVaultPointIndex = 0;
	SetLookingAround(false);
	Movement->SetMovementMode(MOVE_Flying);
	StartItemVaultSegment();
	GetWorldTimerManager().SetTimer(ItemVaultTimer, this, &AYKAIPoliceCharacter::AdvanceItemVault, 0.02f, true);
	return true;
}

void AYKAIPoliceCharacter::StartItemVaultSegment()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->RemoveRootMotionSourceByID(ItemVaultMotionID);
	const TSharedPtr<FRootMotionSource_MoveToForce> Move = MakeShared<FRootMotionSource_MoveToForce>();
	Move->InstanceName = ItemVaultMotionName;
	Move->AccumulateMode = ERootMotionAccumulateMode::Override;
	Move->StartLocation = GetActorLocation();
	Move->TargetLocation = ItemVaultPoints[ItemVaultPointIndex];
	//시험용 값임. 각 구간은 걷기 속도를 쓰되 최소 0.12초 동안 이동함
	Move->Duration = FMath::Max(0.12f, static_cast<float>(FVector::Distance(Move->StartLocation, Move->TargetLocation)) / FMath::Max(1.0f, Movement->MaxWalkSpeed));
	Move->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Move->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	ItemVaultMotionID = Movement->ApplyRootMotionSource(Move);
}

void AYKAIPoliceCharacter::AdvanceItemVault()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!IsVaulting() || !HasAuthority() || !GetController() || Movement->MovementMode != MOVE_Flying
		|| StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		FinishItemVault();
		return;
	}

	const TSharedPtr<FRootMotionSource> Move = Movement->GetRootMotionSourceByID(ItemVaultMotionID);
	if (Move.IsValid() && !Move->Status.HasFlag(ERootMotionSourceStatusFlags::Finished)
		&& !Move->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval))
	{
		return;
	}
	//새 장애물에 걸려 목표에 닿지 못했으면 다음 구간을 시작하지 않음
	if (!GetActorLocation().Equals(ItemVaultPoints[ItemVaultPointIndex], 5.0f)
		|| ++ItemVaultPointIndex >= UE_ARRAY_COUNT(ItemVaultPoints))
	{
		FinishItemVault();
		return;
	}
	StartItemVaultSegment();
}

void AYKAIPoliceCharacter::FinishItemVault()
{
	GetWorldTimerManager().ClearTimer(ItemVaultTimer);
	if (!IsVaulting())
	{
		return;
	}
	ItemVaultPointIndex = INDEX_NONE;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->RemoveRootMotionSourceByID(ItemVaultMotionID);
	ItemVaultMotionID = uint16(ERootMotionSourceID::Invalid);
	Movement->StopMovementKeepPathing();
	//상태이상으로 이동이 꺼졌으면 그 설정을 유지함
	if (Movement->MovementMode == MOVE_Flying)
	{
		Movement->SetMovementMode(MOVE_Falling);
	}
}

void AYKAIPoliceCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FinishItemVault();
	Super::EndPlay(EndPlayReason);
}

void AYKAIPoliceCharacter::UnPossessed()
{
	FinishItemVault();
	Super::UnPossessed();
}
