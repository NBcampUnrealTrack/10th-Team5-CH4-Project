#include "AI/Base/YKAIBTTaskSelectPatrolPoint.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"

UYKAIBTTaskSelectPatrolPoint::UYKAIBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("순찰 지점 선택");
	BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UYKAIBTTaskSelectPatrolPoint, BlackboardKey));
	BlackboardKey.SelectedKeyName = TEXT("PatrolLocation");
}

EBTNodeResult::Type UYKAIBTTaskSelectPatrolPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	//공유 Task에는 Pawn을 저장하지 않고 실행할 때마다 현재 소유자를 확인함
	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	const UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(OwnerComp.GetWorld());
	if (!BlackboardComponent || !ControlledPawn || !NavigationSystem)
	{
		return EBTNodeResult::Failed;
	}

	FNavLocation PatrolLocation;
	if (!NavigationSystem->GetRandomReachablePointInRadius(ControlledPawn->GetActorLocation(), PatrolRadius, PatrolLocation))
	{
		//NavMesh가 없으면 조용히 멈추므로 로그를 남김
		UE_LOG(LogTemp, Warning, TEXT("[Patrol] %s could not find a reachable point."), *ControlledPawn->GetName());
		return EBTNodeResult::Failed;
	}

	BlackboardComponent->SetValueAsVector(BlackboardKey.SelectedKeyName, PatrolLocation.Location);
	return EBTNodeResult::Succeeded;
}
