#include "AI/Police/YKAIBTTaskPoliceRetarget.h"

#include "AI/Police/YKAIPoliceController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

UYKAIBTTaskPoliceRetarget::UYKAIBTTaskPoliceRetarget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("대상 다시 찾기");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UYKAIBTTaskPoliceRetarget, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UYKAIBTTaskPoliceRetarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AYKAIPoliceController* PoliceController = Cast<AYKAIPoliceController>(OwnerComp.GetAIOwner());
	if (!BlackboardComponent || !PoliceController)
	{
		return EBTNodeResult::Failed;
	}

	//후보가 없으면 키를 비우지 않음. 순찰로 빠지지 않고 기존 대상은 Service 해제 규칙을 따름
	if (AActor* NearestPlayer = PoliceController->FindNearestDetectedPlayer())
	{
		BlackboardComponent->SetValueAsObject(BlackboardKey.SelectedKeyName, NearestPlayer);
	}

	return EBTNodeResult::Succeeded;
}
