#include "AI/BT/YKBTTaskSelectPatrolPoint.h"

#include "AI/YKPolicePatrolComponent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/Pawn.h"

UYKBTTaskSelectPatrolPoint::UYKBTTaskSelectPatrolPoint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("순찰 지점 선택");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UYKBTTaskSelectPatrolPoint, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("PatrolTarget");
}

EBTNodeResult::Type UYKBTTaskSelectPatrolPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	if (!IsValid(BlackboardComponent))
	{
		return EBTNodeResult::Failed;
	}

	const UBlackboardData* BlackboardAsset = BlackboardComponent->GetBlackboardAsset();
	if (!IsValid(BlackboardAsset))
	{
		return EBTNodeResult::Failed;
	}

	const FBlackboard::FKey PatrolKeyID = BlackboardComponent->GetKeyID(BlackboardKey.SelectedKeyName);
	const FBlackboardEntry* PatrolKeyEntry = BlackboardAsset->GetKey(PatrolKeyID);
	const UBlackboardKeyType_Object* PatrolKeyType = PatrolKeyEntry ? Cast<UBlackboardKeyType_Object>(PatrolKeyEntry->KeyType.Get()) : nullptr;

	ATargetPoint* PatrolPoint = FindNextPatrolPoint(OwnerComp, PatrolKeyType);
	if (IsValid(PatrolPoint) && BlackboardComponent->SetValue<UBlackboardKeyType_Object>(PatrolKeyID, PatrolPoint))
	{
		return EBTNodeResult::Succeeded;
	}

	//실패한 뒤 이전 순찰 대상을 계속 쓰지 않도록 유효한 키만 비움
	if (PatrolKeyEntry && IsValid(PatrolKeyEntry->KeyType.Get()))
	{
		BlackboardComponent->ClearValue(PatrolKeyID);
	}

	return EBTNodeResult::Failed;
}

ATargetPoint* UYKBTTaskSelectPatrolPoint::FindNextPatrolPoint(const UBehaviorTreeComponent& OwnerComp, const UBlackboardKeyType_Object* PatrolKeyType) const
{
	if (!IsValid(PatrolKeyType) || !IsValid(PatrolKeyType->BaseClass.Get()) || !PatrolKeyType->BaseClass->IsChildOf(AActor::StaticClass()))
	{
		return nullptr;
	}

	//공유 Task에는 Pawn을 저장하지 않고 실행할 때마다 현재 소유자를 확인함
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* PolicePawn = IsValid(AIController) ? AIController->GetPawn() : nullptr;
	if (!IsValid(PolicePawn))
	{
		return nullptr;
	}

	UYKPolicePatrolComponent* PatrolComponent = PolicePawn->FindComponentByClass<UYKPolicePatrolComponent>();
	if (!IsValid(PatrolComponent))
	{
		return nullptr;
	}

	ATargetPoint* PatrolPoint = PatrolComponent->GetNextPatrolPoint();
	return IsValid(PatrolPoint) && PatrolPoint->IsA(PatrolKeyType->BaseClass.Get()) ? PatrolPoint : nullptr;
}
