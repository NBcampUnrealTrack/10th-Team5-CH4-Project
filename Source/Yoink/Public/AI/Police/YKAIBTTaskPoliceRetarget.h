#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskPoliceRetarget.generated.h"

//공격 뒤 감지되는 플레이어 중 가장 가까운 대상으로 다시 고정하는 BT Task임
UCLASS()
class YOINK_API UYKAIBTTaskPoliceRetarget : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskPoliceRetarget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
