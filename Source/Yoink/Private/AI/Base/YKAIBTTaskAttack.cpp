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

uint16 UYKAIBTTaskAttack::GetInstanceMemorySize() const
{
	return sizeof(FYKAIBTTaskAttackMemory);
}

void UYKAIBTTaskAttack::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FYKAIBTTaskAttackMemory>(NodeMemory, InitType);
}

EBTNodeResult::Type UYKAIBTTaskAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	APawn* ControlledPawn = nullptr;
	AActor* TargetActor = nullptr;
	if (!GetAttackActors(OwnerComp, ControlledPawn, TargetActor))
	{
		return EBTNodeResult::Failed;
	}

	BeginAttack(*ControlledPawn);
	CastInstanceNodeMemory<FYKAIBTTaskAttackMemory>(NodeMemory)->RemainingHitDelay = AttackHitDelay;
	return EBTNodeResult::InProgress;
}

void UYKAIBTTaskAttack::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FYKAIBTTaskAttackMemory* Memory = CastInstanceNodeMemory<FYKAIBTTaskAttackMemory>(NodeMemory);
	Memory->RemainingHitDelay -= DeltaSeconds;
	if (Memory->RemainingHitDelay > 0.0f)
	{
		return;
	}

	APawn* ControlledPawn = nullptr;
	AActor* TargetActor = nullptr;
	if (!GetAttackActors(OwnerComp, ControlledPawn, TargetActor))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	//사거리 밖은 헛스윙으로 끝냄. 실패로 끝내면 순찰 가지로 넘어감
	const bool bInRange = FVector::DistSquared(ControlledPawn->GetActorLocation(), TargetActor->GetActorLocation()) <= FMath::Square(AttackRange);
	const bool bAttackFailed = bInRange && !PerformAttack(*ControlledPawn, *TargetActor);
	FinishLatentTask(OwnerComp, bAttackFailed ? EBTNodeResult::Failed : EBTNodeResult::Succeeded);
}

bool UYKAIBTTaskAttack::GetAttackActors(const UBehaviorTreeComponent& OwnerComp, APawn*& OutAttackerPawn, AActor*& OutTargetActor) const
{
	const UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AAIController* AIController = OwnerComp.GetAIOwner();
	OutAttackerPawn = AIController ? AIController->GetPawn() : nullptr;
	OutTargetActor = BlackboardComponent ? Cast<AActor>(BlackboardComponent->GetValueAsObject(BlackboardKey.SelectedKeyName)) : nullptr;
	return OutAttackerPawn && OutTargetActor;
}
