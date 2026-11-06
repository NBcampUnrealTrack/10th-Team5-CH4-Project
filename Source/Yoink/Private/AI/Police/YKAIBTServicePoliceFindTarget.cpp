#include "AI/Police/YKAIBTServicePoliceFindTarget.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "AI/Police/YKAIPoliceController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"

UYKAIBTServicePoliceFindTarget::UYKAIBTServicePoliceFindTarget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("대상 찾기");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UYKAIBTServicePoliceFindTarget, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("TargetActor");
}

uint16 UYKAIBTServicePoliceFindTarget::GetInstanceMemorySize() const
{
	return sizeof(FYKAIBTServicePoliceFindTargetMemory);
}

void UYKAIBTServicePoliceFindTarget::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FYKAIBTServicePoliceFindTargetMemory>(NodeMemory, InitType);
}

void UYKAIBTServicePoliceFindTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AYKAIPoliceController* PoliceController = Cast<AYKAIPoliceController>(OwnerComp.GetAIOwner());
	const APawn* ControlledPawn = PoliceController ? PoliceController->GetPawn() : nullptr;
	const UAIPerceptionComponent* PerceptionComponent = PoliceController ? PoliceController->GetAIPerceptionComponent() : nullptr;
	if (!BlackboardComponent || !ControlledPawn || !PerceptionComponent)
	{
		return;
	}

	TArray<AActor*> SeenActors;
	PerceptionComponent->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), SeenActors);

	FYKAIBTServicePoliceFindTargetMemory* Memory = CastInstanceNodeMemory<FYKAIBTServicePoliceFindTargetMemory>(NodeMemory);
	AActor* CurrentTarget = Cast<AActor>(BlackboardComponent->GetValueAsObject(BlackboardKey.SelectedKeyName));
	if (CurrentTarget)
	{
		const bool bHidden = !SeenActors.Contains(CurrentTarget)
			&& FVector::DistSquared(ControlledPawn->GetActorLocation(), CurrentTarget->GetActorLocation()) > FMath::Square(ReleaseDistance);
		Memory->HiddenTime = bHidden ? Memory->HiddenTime + DeltaSeconds : 0.0f;
		if (Memory->HiddenTime < HiddenTimeToRelease)
		{
			return;
		}
	}

	//대상이 없거나 해제됐을 때만 새 대상을 찾음. 없으면 nullptr이 들어가서 순찰로 돌아감
	Memory->HiddenTime = 0.0f;
	AActor* NewTarget = PoliceController->FindNearestDetectedPlayer();
	BlackboardComponent->SetValueAsObject(BlackboardKey.SelectedKeyName, NewTarget);

	//추격이 끝나면 가장 가까운 순찰 지점부터 다시 돎
	UYKAIPatrolComponent* PatrolComponent = ControlledPawn->FindComponentByClass<UYKAIPatrolComponent>();
	if (CurrentTarget && !NewTarget && PatrolComponent)
	{
		PatrolComponent->SelectNearestPatrolPoint(ControlledPawn->GetActorLocation());
	}
}
