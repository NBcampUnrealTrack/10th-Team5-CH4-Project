#include "AI/Police/YKAIPoliceController.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "Characters/YKPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"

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

AActor* AYKAIPoliceController::FindNearestDetectedPlayer() const
{
	const APawn* ControlledPawn = GetPawn();
	const UAIPerceptionComponent* SightPerception = GetAIPerceptionComponent();
	if (!ControlledPawn || !SightPerception)
	{
		return nullptr;
	}

	TArray<AActor*> SeenActors;
	SightPerception->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), SeenActors);

	AActor* NearestPlayer = nullptr;
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APlayerController* PlayerController = Iterator->Get();
		AYKPlayerCharacter* PlayerCharacter = PlayerController ? Cast<AYKPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!PlayerCharacter)
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(ControlledPawn->GetActorLocation(), PlayerCharacter->GetActorLocation());
		const bool bDetected = SeenActors.Contains(PlayerCharacter) || DistanceSquared <= FMath::Square(DetectionRadius);
		if (bDetected && DistanceSquared < NearestDistanceSquared)
		{
			NearestPlayer = PlayerCharacter;
			NearestDistanceSquared = DistanceSquared;
		}
	}

	return NearestPlayer;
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
