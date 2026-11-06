#include "AI/Police/YKAIPoliceController.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "GameFramework/Pawn.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"

DEFINE_LOG_CATEGORY_STATIC(LogYKAIPolice, Log, All);

AYKAIPoliceController::AYKAIPoliceController()
{
	UAIPerceptionComponent* SightPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
	UAISenseConfig_Sight* SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));

	//시험용 시야 값임. BP의 AIPerception에서 조정할 수 있음
	SightConfig->SightRadius = 1500.0f;
	SightConfig->LoseSightRadius = 1800.0f;
	SightConfig->PeripheralVisionAngleDegrees = 60.0f;
	//팀 설정이 없어서 플레이어가 Neutral로 분류됨
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

	SightPerception->ConfigureSense(*SightConfig);
	SightPerception->SetDominantSense(SightConfig->GetSenseImplementation());
	SetPerceptionComponent(*SightPerception);
}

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
