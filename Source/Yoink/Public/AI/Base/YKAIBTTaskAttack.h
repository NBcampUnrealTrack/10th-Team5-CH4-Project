#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "YKAIBTTaskAttack.generated.h"

//노드는 여러 AI가 공유하므로 AI별 남은 시간은 노드 메모리에 둠
struct FYKAIBTTaskAttackMemory
{
	float RemainingHitDelay = 0.0f;
};

//Blackboard 대상을 확인하고 AI별 공격으로 넘기는 공통 BT Task임
UCLASS(Abstract)
class YOINK_API UYKAIBTTaskAttack : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTTaskAttack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	//공격 동작을 시작할 때 호출함. 애니메이션처럼 맞기 전에 보여 줄 것을 처리함
	virtual void BeginAttack(APawn& AttackerPawn) {}

	//AI마다 공격 방식을 구현함. 노드를 여러 AI가 공유하므로 멤버에 AI별 값을 저장하면 안 됨
	virtual bool PerformAttack(APawn& AttackerPawn, AActor& TargetActor) PURE_VIRTUAL(UYKAIBTTaskAttack::PerformAttack, return false;);

private:
	bool GetAttackActors(const UBehaviorTreeComponent& OwnerComp, APawn*& OutAttackerPawn, AActor*& OutTargetActor) const;

	//시험용 값임. 공격 시작 뒤 판정까지 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float AttackHitDelay = 0.2f;

	//시험용 값임. 판정 순간 이 거리 밖이면 맞지 않음. 단위는 cm임
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = "0.0"))
	float AttackRange = 300.0f;
};
