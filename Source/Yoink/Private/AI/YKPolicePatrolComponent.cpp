#include "AI/YKPolicePatrolComponent.h"

#include "Engine/TargetPoint.h"

UYKPolicePatrolComponent::UYKPolicePatrolComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYKPolicePatrolComponent::ResetPatrolRoute()
{
	NextPatrolPointIndex = 0;
}

ATargetPoint* UYKPolicePatrolComponent::GetNextPatrolPoint()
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
