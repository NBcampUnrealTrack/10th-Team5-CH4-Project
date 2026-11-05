#include "AI/YKPoliceAIController.h"

#include "AI/YKPolicePatrolComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogYKPoliceAI, Log, All);

void AYKPoliceAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!HasAuthority() || !IsValid(InPawn))
	{
		return;
	}

	UYKPolicePatrolComponent* PatrolComponent = InPawn->FindComponentByClass<UYKPolicePatrolComponent>();
	if (!IsValid(PatrolComponent))
	{
		UE_LOG(LogYKPoliceAI, Warning, TEXT("Police pawn needs a YKPolicePatrolComponent."));
		return;
	}

	if (!IsValid(BehaviorTreeAsset) || !IsValid(BehaviorTreeAsset->BlackboardAsset))
	{
		UE_LOG(LogYKPoliceAI, Warning, TEXT("Police controller needs a Behavior Tree with a Blackboard asset."));
		return;
	}

	PatrolComponent->ResetPatrolRoute();
	//RunBehaviorTree가 트리에 연결된 Blackboard 컴포넌트도 준비함
	if (!RunBehaviorTree(BehaviorTreeAsset))
	{
		UE_LOG(LogYKPoliceAI, Warning, TEXT("Police Behavior Tree could not start."));
	}
}
