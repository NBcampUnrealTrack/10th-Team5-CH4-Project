#include "AI/Police/YKAIPoliceController.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"

FSharedConstNavQueryFilter AYKAIPoliceController::GetPoliceNavigationFilter(const ANavigationData& NavData) const
{
	FSharedNavQueryFilter Filter = UNavigationQueryFilter::GetQueryFilter(NavData, this, GetDefaultNavigationFilterClass())->GetCopy();
	TArray<FSupportedAreaData> Areas;
	NavData.GetSupportedAreas(Areas);
	for (const FSupportedAreaData& Area : Areas)
	{
		//기존 필터를 복사해서 경찰의 길찾기·복귀·돌진에 같은 금지 영역을 적용함
		if (Area.AreaClass && Area.AreaID >= 0 && Area.AreaID <= MAX_uint8
			&& (Area.AreaClass->IsChildOf(UNavArea_Null::StaticClass()) || Area.AreaClass->IsChildOf(UNavArea_Obstacle::StaticClass())))
		{
			Filter->SetExcludedArea(static_cast<uint8>(Area.AreaID));
		}
	}
	return Filter;
}

bool AYKAIPoliceController::ProjectAllowedNavigation(const FVector& Location,
	const FVector& Extent, FNavLocation& OutLocation) const
{
	const APawn* ControlledPawn = GetPawn();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav && ControlledPawn ? Nav->GetNavDataForProps(ControlledPawn->GetNavAgentPropertiesRef(), Location) : nullptr;
	if (!NavData || !Nav->ProjectPointToNavigation(Location, OutLocation, Extent, NavData, GetPoliceNavigationFilter(*NavData)))
	{
		return false;
	}
	if (const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(NavData))
	{
		const UClass* Area = Recast->GetAreaClass(Recast->GetPolyAreaID(OutLocation.NodeRef));
		//Obstacle은 비용만 높은 영역이라 투영 성공만으로 금지 구역을 구분할 수 없음
		if (Area && (Area->IsChildOf(UNavArea_Null::StaticClass()) || Area->IsChildOf(UNavArea_Obstacle::StaticClass())))
		{
			return false;
		}
	}
	return true;
}

bool AYKAIPoliceController::IsNavigationLocationAllowed(const FVector& FeetLocation) const
{
	const AYKAIPoliceCharacter* Police = GetPawn<AYKAIPoliceCharacter>();
	FNavLocation Projected;
	return Police && ProjectAllowedNavigation(FeetLocation,
		FVector(5.0f, 5.0f, Police->GetCharacterMovement()->MaxStepHeight), Projected)
		&& FVector::DistSquared2D(FeetLocation, Projected.Location) <= FMath::Square(5.0f);
}

bool AYKAIPoliceController::IsNavigationSegmentAllowed(const FVector& FeetStart, const FVector& FeetEnd) const
{
	if (!IsNavigationLocationAllowed(FeetStart) || !IsNavigationLocationAllowed(FeetEnd))
	{
		return false;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(GetPawn()->GetNavAgentPropertiesRef(), FeetStart) : nullptr;
	FVector Hit;
	return NavData && !NavData->Raycast(FeetStart, FeetEnd, Hit, GetPoliceNavigationFilter(*NavData), this);
}

bool AYKAIPoliceController::CanWalkBackToNavigation(const FVector& FeetTarget) const
{
	const AYKAIPoliceCharacter* Police = GetPawn<AYKAIPoliceCharacter>();
	const UCharacterMovementComponent* Movement = Police->GetCharacterMovement();
	const UCapsuleComponent* Capsule = Police->GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Feet = Police->GetActorLocation() - FVector::UpVector * HalfHeight;
	if (FMath::Abs(FeetTarget.Z - Feet.Z) > Movement->MaxStepHeight)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PoliceNavigationReturn), false, Police);
	const FVector CenterOffset = FVector::UpVector * (HalfHeight + Movement->MaxStepHeight * 0.5f);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Feet + CenterOffset, FeetTarget + CenterOffset,
		FQuat::Identity, FCollisionObjectQueryParams::AllObjects,
		FCollisionShape::MakeCapsule(FMath::Max(1.0f, Radius - 2.0f),
			FMath::Max(Radius, HalfHeight - Movement->MaxStepHeight * 0.5f)), Params);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		if (Component && Component->GetCollisionResponseToChannel(Capsule->GetCollisionObjectType()) == ECR_Block
			&& Capsule->GetCollisionResponseToChannel(Component->GetCollisionObjectType()) == ECR_Block
			&& Hit.ImpactNormal.Z < Movement->GetWalkableFloorZ()
			&& (!Hit.bStartPenetrating || FVector::DotProduct(FeetTarget - Feet, Hit.Normal) < -KINDA_SMALL_NUMBER))
		{
			return false;
		}
	}
	//다른 층이나 낭떠러지를 향하지 않도록 발밑 높이를 나눠서 확인함
	const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Feet, FeetTarget) / FMath::Max(10.0f, Radius)));
	float PreviousFloorZ = Feet.Z;
	for (int32 Index = 1; Index <= Samples; ++Index)
	{
		const FVector Probe = FMath::Lerp(Feet, FeetTarget, static_cast<float>(Index) / Samples);
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor, Probe + FVector::UpVector * Movement->MaxStepHeight,
			Probe - FVector::UpVector * (Movement->MaxStepHeight + 5.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params)
			|| !Movement->IsWalkable(Floor) || FMath::Abs(Floor.ImpactPoint.Z - PreviousFloorZ) > Movement->MaxStepHeight)
		{
			return false;
		}
		PreviousFloorZ = Floor.ImpactPoint.Z;
	}
	return !GetWorld()->OverlapBlockingTestByChannel(FeetTarget + FVector::UpVector * (HalfHeight + 2.0f),
		FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(FMath::Max(1.0f, Radius - 2.0f), FMath::Max(Radius, HalfHeight - 2.0f)),
		Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool AYKAIPoliceController::FindNavigationReturnTarget(FVector& OutTarget) const
{
	const AYKAIPoliceCharacter* Police = GetPawn<AYKAIPoliceCharacter>();
	const FVector Feet = Police->GetActorLocation() - FVector::UpVector * Police->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float BestDistance = TNumericLimits<float>::Max();
	const auto TryCandidate = [&](const FVector& Candidate, const FVector& Extent)
	{
		FNavLocation Projected;
		if (!ProjectAllowedNavigation(Candidate, Extent, Projected)
			|| !IsNavigationLocationAllowed(Projected.Location))
		{
			return;
		}
		const float Distance = FVector::DistSquared2D(Feet, Projected.Location);
		if (Distance > FMath::Square(2000.0f) || Distance >= BestDistance || !CanWalkBackToNavigation(Projected.Location))
		{
			return;
		}
		BestDistance = Distance;
		OutTarget = Projected.Location;
	};
	const FVector SmallExtent(50.0f, 50.0f, Police->GetCharacterMovement()->MaxStepHeight);
	if (FAISystem::IsValidLocation(LastValidNavigationLocation))
	{
		TryCandidate(LastValidNavigationLocation, SmallExtent);
	}
	TryCandidate(Feet, FVector(2000.0f, 2000.0f, SmallExtent.Z));
	for (float Distance : {150.0f, 300.0f, 600.0f, 1200.0f, 2000.0f})
	{
		for (int32 Direction = 0; Direction < 8; ++Direction)
		{
			const float Angle = Direction * PI / 4.0f;
			TryCandidate(Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Distance, SmallExtent);
		}
	}
	return BestDistance < TNumericLimits<float>::Max();
}

bool AYKAIPoliceController::UpdateNavigationRecovery(float DeltaSeconds)
{
	AYKAIPoliceCharacter* Police = GetPawn<AYKAIPoliceCharacter>();
	UCharacterMovementComponent* Movement = Police->GetCharacterMovement();
	if (!Movement->IsMovingOnGround() || Police->IsAttacking() || Police->IsPushingItem()
		|| !CanTarget(Police))
	{
		FinishNavigationRecovery(false);
		return false;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || !Nav->GetNavDataForProps(Police->GetNavAgentPropertiesRef(), Police->GetActorLocation())
		|| UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))
	{
		FinishNavigationRecovery();
		return false;
	}
	const FVector Feet = Police->GetActorLocation() - FVector::UpVector * Police->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	NavigationCheckElapsed += DeltaSeconds;
	if (NavigationCheckElapsed >= 0.25f || (bReturningToNavigation
		&& FVector::DistSquared2D(Feet, NavigationReturnTarget) <= FMath::Square(10.0f)))
	{
		NavigationCheckElapsed = 0.0f;
		if (IsNavigationLocationAllowed(Feet))
		{
			LastValidNavigationLocation = Feet;
			FinishNavigationRecovery();
			return false;
		}
		if (!bReturningToNavigation)
		{
			bReturningToNavigation = true;
			if (BrainComponent && BrainComponent->IsRunning() && !BrainComponent->IsPaused())
			{
				bPausedNavigationLogic = true;
				BrainComponent->PauseLogic(TEXT("Return to navigable ground"));
			}
			StopMovement();
			Movement->StopMovementImmediately();
			Police->SetLookingAround(false);
		}
		if (!FAISystem::IsValidLocation(NavigationReturnTarget) || !IsNavigationLocationAllowed(NavigationReturnTarget)
			|| !CanWalkBackToNavigation(NavigationReturnTarget))
		{
			NavigationReturnTarget = FAISystem::InvalidLocation;
			FindNavigationReturnTarget(NavigationReturnTarget);
		}
	}
	if (bReturningToNavigation && FAISystem::IsValidLocation(NavigationReturnTarget))
	{
		SetFocalPoint(NavigationReturnTarget, EAIFocusPriority::Move);
		Police->AddMovementInput((NavigationReturnTarget - Feet).GetSafeNormal2D());
	}
	return bReturningToNavigation;
}

void AYKAIPoliceController::FinishNavigationRecovery(bool bStopMovement)
{
	if (!bReturningToNavigation)
	{
		return;
	}
	bReturningToNavigation = false;
	NavigationReturnTarget = FAISystem::InvalidLocation;
	ClearFocus(EAIFocusPriority::Move);
	const bool bCanResume = CanTarget(GetPawn());
	if (bStopMovement && bCanResume)
	{
		if (AYKAIPoliceCharacter* Police = GetPawn<AYKAIPoliceCharacter>())
		{
			Police->GetCharacterMovement()->StopMovementImmediately();
		}
	}
	//상태이상으로 다시 멈춘 행동 트리는 상태가 풀릴 때 캐릭터가 재개함
	if (bPausedNavigationLogic && BrainComponent && bCanResume)
	{
		BrainComponent->ResumeLogic(TEXT("Navigation recovery finished"));
	}
	bPausedNavigationLogic = false;
}

void AYKAIPoliceController::OnUnPossess()
{
	Super::OnUnPossess();
	FinishNavigationRecovery(false);
	LastValidNavigationLocation = FAISystem::InvalidLocation;
}
