#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskAttack.generated.h"

//Blackboard 대상을 확인하고 AI별 공격으로 넘기는 공통 BT Task임
//공격 모션이 끝날 때까지 Task를 붙잡아 두어, 모션 중에 순찰·추격으로 넘어가지 않게 함
UCLASS(Abstract)
class YOINK_API UYKAIBTTaskAttack : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskAttack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	//AI마다 공격 모션과 판정을 시작함. 시작하지 못하면 false. 노드를 여러 AI가 공유하므로 멤버에 AI별 값을 저장하면 안 됨
	virtual bool BeginAttack(APawn& AttackerPawn, AActor& TargetActor) PURE_VIRTUAL(UYKAIBTTaskAttack::BeginAttack, return false;);

	//공격 모션이 아직 재생 중인지임. false가 되면 Task를 끝냄
	virtual bool IsAttacking(const APawn& AttackerPawn) const PURE_VIRTUAL(UYKAIBTTaskAttack::IsAttacking, return false;);

private:
	bool GetAttackActors(const UBehaviorTreeComponent& OwnerComp, APawn*& OutAttackerPawn, AActor*& OutTargetActor) const;
};
