#include "AI/Base/YKAIBTTaskLookAround.h"

#include "AI/Base/YKAICharacter.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Pawn.h"

UYKAIBTTaskLookAround::UYKAIBTTaskLookAround(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	INIT_TASK_NODE_NOTIFY_FLAGS();
	NodeName = TEXT("주변 살피기");
}

uint16 UYKAIBTTaskLookAround::GetInstanceMemorySize() const
{
	return sizeof(FYKAIBTTaskLookAroundMemory);
}

void UYKAIBTTaskLookAround::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FYKAIBTTaskLookAroundMemory>(NodeMemory, InitType);
}

EBTNodeResult::Type UYKAIBTTaskLookAround::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	if (!ControlledPawn)
	{
		return EBTNodeResult::Failed;
	}

	FYKAIBTTaskLookAroundMemory* Memory = CastInstanceNodeMemory<FYKAIBTTaskLookAroundMemory>(NodeMemory);
	Memory->ElapsedTime = 0.0f;
	Memory->StartYaw = ControlledPawn->GetActorRotation().Yaw;
	SetLookingAround(OwnerComp, true);
	return EBTNodeResult::InProgress;
}

void UYKAIBTTaskLookAround::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	SetLookingAround(OwnerComp, false);
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

void UYKAIBTTaskLookAround::SetLookingAround(const UBehaviorTreeComponent& OwnerComp, bool bLookingAround)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	if (AYKAICharacter* AICharacter = AIController ? Cast<AYKAICharacter>(AIController->GetPawn()) : nullptr)
	{
		AICharacter->SetLookingAround(bLookingAround);
	}
}

void UYKAIBTTaskLookAround::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	if (!ControlledPawn)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	FYKAIBTTaskLookAroundMemory* Memory = CastInstanceNodeMemory<FYKAIBTTaskLookAroundMemory>(NodeMemory);
	Memory->ElapsedTime = FMath::Min(Memory->ElapsedTime + DeltaSeconds, LookDuration);

	//사인 곡선이라 좌우 끝에서 천천히 돌고 처음 방향으로 돌아옴
	const float Yaw = Memory->StartYaw + LookAngle * FMath::Sin(UE_TWO_PI * Memory->ElapsedTime / LookDuration);
	ControlledPawn->SetActorRotation(FRotator(0.0f, Yaw, 0.0f));

	if (Memory->ElapsedTime >= LookDuration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}
