#include "AI/Police/YKAIBTServicePoliceFindTarget.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Characters/YKPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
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
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	const UAIPerceptionComponent* PerceptionComponent = AIController ? AIController->GetAIPerceptionComponent() : nullptr;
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
	BlackboardComponent->SetValueAsObject(BlackboardKey.SelectedKeyName, FindNewTarget(*ControlledPawn, SeenActors));
}

AActor* UYKAIBTServicePoliceFindTarget::FindNewTarget(const APawn& ControlledPawn, const TArray<AActor*>& SeenActors) const
{
	AActor* NearestPlayer = nullptr;
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator Iterator = ControlledPawn.GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APlayerController* PlayerController = Iterator->Get();
		AYKPlayerCharacter* PlayerCharacter = PlayerController ? Cast<AYKPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!PlayerCharacter)
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(ControlledPawn.GetActorLocation(), PlayerCharacter->GetActorLocation());
		const bool bDetected = SeenActors.Contains(PlayerCharacter) || DistanceSquared <= FMath::Square(DetectionRadius);
		if (bDetected && DistanceSquared < NearestDistanceSquared)
		{
			NearestPlayer = PlayerCharacter;
			NearestDistanceSquared = DistanceSquared;
		}
	}

	return NearestPlayer;
}
