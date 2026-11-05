#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKPolicePatrolComponent.generated.h"

class ATargetPoint;

//경찰 Pawn에 붙어서 순찰 지점 목록과 다음 순서를 들고 있는 컴포넌트임
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKPolicePatrolComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKPolicePatrolComponent();

	//순찰을 첫 지점부터 다시 시작함
	void ResetPatrolRoute();

	//다음 유효한 지점을 돌려주고 순서를 넘김. 없으면 nullptr임
	ATargetPoint* GetNextPatrolPoint();

private:
	//레벨에 놓인 경찰마다 따로 지정하는 순찰 지점임
	UPROPERTY(EditInstanceOnly, Category = "Police|Patrol")
	TArray<TObjectPtr<ATargetPoint>> PatrolPoints;

	int32 NextPatrolPointIndex = 0;
};
