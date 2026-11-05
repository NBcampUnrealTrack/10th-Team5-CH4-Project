#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKBTTaskSelectPatrolPoint.generated.h"

class ATargetPoint;
class UBlackboardKeyType_Object;

//순찰 컴포넌트의 다음 지점을 Blackboard 키에 넣는 BT Task임
UCLASS()
class YOINK_API UYKBTTaskSelectPatrolPoint : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
	//경찰 Pawn의 순찰 컴포넌트에서 키 타입에 맞는 다음 지점을 찾음. 없으면 nullptr임
	ATargetPoint* FindNextPatrolPoint(const UBehaviorTreeComponent& OwnerComp, const UBlackboardKeyType_Object* PatrolKeyType) const;
};
