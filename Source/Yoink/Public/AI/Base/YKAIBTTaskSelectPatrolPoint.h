#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskSelectPatrolPoint.generated.h"

//맵에서 갈 수 있는 랜덤 지점을 Blackboard 키에 넣는 BT Task임
UCLASS()
class YOINK_API UYKAIBTTaskSelectPatrolPoint : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
	//맵 전체를 덮도록 크게 둠. 갈 수 있는 지점만 뽑힘. 단위는 cm임
	UPROPERTY(EditAnywhere, Category = "Patrol", meta = (ClampMin = "0.0"))
	float PatrolRadius = 100000.0f;
};
