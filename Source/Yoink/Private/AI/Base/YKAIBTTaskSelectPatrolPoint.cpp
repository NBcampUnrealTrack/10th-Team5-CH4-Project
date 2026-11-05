#include "AI/Base/YKAIBTTaskSelectPatrolPoint.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/Pawn.h"

UYKAIBTTaskSelectPatrolPoint::UYKAIBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("순찰 지점 선택");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UYKAIBTTaskSelectPatrolPoint, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("PatrolTarget");
}

EBTNodeResult::Type UYKAIBTTaskSelectPatrolPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	//공유 Task에는 Pawn을 저장하지 않고 실행할 때마다 현재 소유자를 확인함
	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	UYKAIPatrolComponent* PatrolComponent = ControlledPawn ? ControlledPawn->FindComponentByClass<UYKAIPatrolComponent>() : nullptr;
	if (!BlackboardComponent || !PatrolComponent)
	{
		return EBTNodeResult::Failed;
	}

	//지점이 없으면 nullptr이 들어가서 이전 순찰 대상을 계속 쓰지 않음
	ATargetPoint* PatrolPoint = PatrolComponent->GetNextPatrolPoint();
	BlackboardComponent->SetValueAsObject(BlackboardKey.SelectedKeyName, PatrolPoint);
	return PatrolPoint ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}
