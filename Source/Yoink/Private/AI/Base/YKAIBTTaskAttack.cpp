#include "AI/Base/YKAIBTTaskAttack.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"

UYKAIBTTaskAttack::UYKAIBTTaskAttack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	INIT_TASK_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("공격");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UYKAIBTTaskAttack, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UYKAIBTTaskAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	APawn* ControlledPawn = nullptr;
	AActor* TargetActor = nullptr;
	if (!GetAttackActors(OwnerComp, ControlledPawn, TargetActor) || !BeginAttack(*ControlledPawn, *TargetActor))
	{
		return EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

void UYKAIBTTaskAttack::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	if (!ControlledPawn)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	//맞았는지는 공격 중에 판정이 따로 처리하므로 모션이 끝나면 성공으로 끝냄
	if (!IsAttacking(*ControlledPawn))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

bool UYKAIBTTaskAttack::GetAttackActors(const UBehaviorTreeComponent& OwnerComp, APawn*& OutAttackerPawn, AActor*& OutTargetActor) const
{
	const UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AAIController* AIController = OwnerComp.GetAIOwner();
	OutAttackerPawn = AIController ? AIController->GetPawn() : nullptr;
	OutTargetActor = BlackboardComponent ? Cast<AActor>(BlackboardComponent->GetValueAsObject(BlackboardKey.SelectedKeyName)) : nullptr;
	return OutAttackerPawn && OutTargetActor;
}
