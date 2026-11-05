#include "AI/Police/YKAIPoliceController.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogYKAIPolice, Log, All);

void AYKAIPoliceController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!HasAuthority() || !IsValid(InPawn))
	{
		return;
	}

	UYKAIPatrolComponent* PatrolComponent = InPawn->FindComponentByClass<UYKAIPatrolComponent>();
	if (!IsValid(PatrolComponent))
	{
		UE_LOG(LogYKAIPolice, Warning, TEXT("Police pawn needs a YKAIPatrolComponent."));
		return;
	}

	if (!IsValid(BehaviorTreeAsset) || !IsValid(BehaviorTreeAsset->BlackboardAsset))
	{
		UE_LOG(LogYKAIPolice, Warning, TEXT("Police controller needs a Behavior Tree with a Blackboard asset."));
		return;
	}

	PatrolComponent->ResetPatrolRoute();
	//RunBehaviorTree가 트리에 연결된 Blackboard 컴포넌트도 준비함
	if (!RunBehaviorTree(BehaviorTreeAsset))
	{
		UE_LOG(LogYKAIPolice, Warning, TEXT("Police Behavior Tree could not start."));
	}
}
