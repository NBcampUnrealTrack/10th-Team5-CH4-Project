#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskSelectPatrolPoint.generated.h"

//순찰 컴포넌트의 다음 지점을 Blackboard 키에 넣는 BT Task임
UCLASS()
class YOINK_API UYKAIBTTaskSelectPatrolPoint : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
