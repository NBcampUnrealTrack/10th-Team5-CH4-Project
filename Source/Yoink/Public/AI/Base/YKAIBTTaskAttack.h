#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskAttack.generated.h"

//Blackboard 대상을 확인하고 AI별 공격으로 넘기는 공통 BT Task임
UCLASS(Abstract)
class YOINK_API UYKAIBTTaskAttack : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskAttack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	//AI마다 공격 방식을 구현함. 노드를 여러 AI가 공유하므로 멤버에 AI별 값을 저장하면 안 됨
	virtual bool PerformAttack(APawn& AttackerPawn, AActor& TargetActor) PURE_VIRTUAL(UYKAIBTTaskAttack::PerformAttack, return false;);
};
