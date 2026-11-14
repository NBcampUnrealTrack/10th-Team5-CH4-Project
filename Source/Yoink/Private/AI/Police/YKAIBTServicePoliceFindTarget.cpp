#include "AI/Police/YKAIBTServicePoliceFindTarget.h"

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

	//시험용 값임. 기본 0.5초면 거리 감지 300cm를 걷는 속도로 지나가는 시간과 같아서 늦게 잡힘. 단위는 초임
	Interval = 0.1f;
	RandomDeviation = 0.0f;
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
		if (AYKAIPoliceController::CanTarget(CurrentTarget) && Memory->HiddenTime < HiddenTimeToRelease)
		{
			return;
		}
	}

	//대상이 없거나 해제됐을 때만 새 대상을 찾음. 없으면 nullptr이 들어가서 순찰로 돌아감
	Memory->HiddenTime = 0.0f;
	AActor* NewTarget = PoliceController->FindNearestDetectedPlayer();
	BlackboardComponent->SetValueAsObject(BlackboardKey.SelectedKeyName, NewTarget);

	//대상이 없다가 새로 잡히면 하던 순찰 이동·주변 살피기를 끊고 루트부터 다시 골라 바로 추격함
	//트리의 데코레이터 중단 설정에 기대지 않고 여기서 보장함
	if (!CurrentTarget && NewTarget)
	{
		OwnerComp.RestartTree();
	}

	//확인용 로그임. 시작 직후 인식이 늦는 게 감지 쪽인지 행동 트리 쪽인지 가린 뒤 지움. 대상이 바뀔 때만 남김
	if (NewTarget != CurrentTarget)
	{
		UE_LOG(LogTemp, Log, TEXT("[PoliceTarget] %s Target=%s Seen=%d Distance=%.0f"),
			*ControlledPawn->GetName(), *GetNameSafe(NewTarget), SeenActors.Contains(NewTarget) ? 1 : 0,
			NewTarget ? FVector::Dist(ControlledPawn->GetActorLocation(), NewTarget->GetActorLocation()) : 0.0f);
	}
}
