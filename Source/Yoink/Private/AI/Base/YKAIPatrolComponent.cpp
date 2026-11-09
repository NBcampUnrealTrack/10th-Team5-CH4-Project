#include "AI/Base/YKAIPatrolComponent.h"

#include "Engine/TargetPoint.h"

UYKAIPatrolComponent::UYKAIPatrolComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYKAIPatrolComponent::ResetPatrolRoute()
{
	NextPatrolPointIndex = 0;
}

ATargetPoint* UYKAIPatrolComponent::GetNextPatrolPoint()
{
	if (PatrolPoints.IsEmpty())
	{
		NextPatrolPointIndex = 0;
		return nullptr;
	}

	if (!PatrolPoints.IsValidIndex(NextPatrolPointIndex))
	{
		NextPatrolPointIndex = 0;
	}

	//유효하지 않은 지점은 건너뛰고 목록을 최대 한 바퀴만 확인함
	for (int32 CheckedPointCount = 0; CheckedPointCount < PatrolPoints.Num(); ++CheckedPointCount)
	{
		ATargetPoint* PatrolPoint = PatrolPoints[NextPatrolPointIndex].Get();
		NextPatrolPointIndex = (NextPatrolPointIndex + 1) % PatrolPoints.Num();

		if (IsValid(PatrolPoint))
		{
			return PatrolPoint;
		}
	}

	return nullptr;
}

void UYKAIPatrolComponent::SelectNearestPatrolPoint(const FVector& Location)
{
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (int32 PointIndex = 0; PointIndex < PatrolPoints.Num(); ++PointIndex)
	{
		const ATargetPoint* PatrolPoint = PatrolPoints[PointIndex].Get();
		if (!IsValid(PatrolPoint))
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(Location, PatrolPoint->GetActorLocation());
		if (DistanceSquared < NearestDistanceSquared)
		{
			NextPatrolPointIndex = PointIndex;
			NearestDistanceSquared = DistanceSquared;
		}
	}
}
