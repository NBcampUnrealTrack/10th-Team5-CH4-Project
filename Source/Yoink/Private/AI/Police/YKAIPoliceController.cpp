#include "AI/Police/YKAIPoliceController.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/YKStatusEffectComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"

DEFINE_LOG_CATEGORY_STATIC(LogYKAIPolice, Log, All);

AYKAIPoliceController::AYKAIPoliceController()
{
	PrimaryActorTick.bCanEverTick = true;

	UAIPerceptionComponent* SightPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
	UAISenseConfig_Sight* SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));

	//시작값임. 빙의하면 경찰 캐릭터의 시야 값으로 바뀜
	SightConfig->SightRadius = 2000.0f;
	SightConfig->LoseSightRadius = 2200.0f;
	SightConfig->PeripheralVisionAngleDegrees = 75.0f;
	//팀 설정이 없어서 플레이어가 Neutral로 분류됨
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

	UAISenseConfig_Hearing* HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
	//벽 너머와 등 뒤의 소리도 이 거리 안이면 들음. 단위는 cm임
	HearingConfig->HearingRange = 1000.0f;
	//소리는 순간 이벤트라 1초 뒤 잊게 함. 기본값이면 계속 들린 상태로 남음
	HearingConfig->SetMaxAge(1.0f);
	HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	//소리는 팀 ID끼리 비교함. 경찰과 플레이어가 둘 다 NoTeam이면 Friendly로 판정돼서 같이 켬
	HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;

	SightPerception->ConfigureSense(*SightConfig);
	SightPerception->ConfigureSense(*HearingConfig);
	SightPerception->SetDominantSense(SightConfig->GetSenseImplementation());
	SetPerceptionComponent(*SightPerception);
}

void AYKAIPoliceController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	AYKAIPoliceCharacter* PoliceCharacter = GetPawn<AYKAIPoliceCharacter>();
	UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();
	UCharacterMovementComponent* Movement = PoliceCharacter ? PoliceCharacter->GetCharacterMovement() : nullptr;
	if (!Movement || !PathFollowing || PoliceCharacter->IsPushingItem()
		|| PathFollowing->GetStatus() != EPathFollowingStatus::Moving || !Movement->IsMovingOnGround()
		|| PoliceCharacter->IsAttacking())
	{
		MoveSampleElapsed = 0.0f;
		return;
	}

	//쫓는 걸 멈추지 않게 막히기 전부터 바로 앞을 자주 확인하고, 밀어도 이동은 멈추지 않음
	MoveSampleElapsed += DeltaSeconds;
	if (MoveSampleElapsed < 0.05f)
	{
		return;
	}
	MoveSampleElapsed = 0.0f;

	const FNavPathSharedPtr Path = PathFollowing->GetPath();
	if (Path.IsValid() && Path->IsValid() && Path->GetPathPoints().Num() >= 2)
	{
		PoliceCharacter->TryPushBlockingItem(GetImmediateMoveDestination());
	}
}

void AYKAIPoliceController::SetSight(float SightRadius, float SightAngle)
{
	UAIPerceptionComponent* SightPerception = GetAIPerceptionComponent();
	UAISenseConfig_Sight* SightConfig = SightPerception ? SightPerception->GetSenseConfig<UAISenseConfig_Sight>() : nullptr;
	if (!SightConfig)
	{
		return;
	}

	SightConfig->SightRadius = SightRadius;
	//놓치는 거리는 찾는 거리보다 길어야 경계에서 깜빡이지 않음
	SightConfig->LoseSightRadius = SightRadius + 200.0f;
	SightConfig->PeripheralVisionAngleDegrees = SightAngle;
	//값을 바꾼 뒤 다시 등록해야 감지 시스템에 반영됨
	SightPerception->ConfigureSense(*SightConfig);
}

bool AYKAIPoliceController::CanTarget(const AActor* Actor)
{
	const UYKStatusEffectComponent* StatusEffectComponent = Actor ? Actor->FindComponentByClass<UYKStatusEffectComponent>() : nullptr;
	return StatusEffectComponent && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None;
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

	TArray<AActor*> HeardActors;
	SightPerception->GetCurrentlyPerceivedActors(UAISense_Hearing::StaticClass(), HeardActors);

	AActor* NearestPlayer = nullptr;
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APlayerController* PlayerController = Iterator->Get();
		AYKPlayerCharacter* PlayerCharacter = PlayerController ? Cast<AYKPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!CanTarget(PlayerCharacter) || IsTargetedByCloserPolice(PlayerCharacter))
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(ControlledPawn->GetActorLocation(), PlayerCharacter->GetActorLocation());
		const bool bDetected = SeenActors.Contains(PlayerCharacter) || HeardActors.Contains(PlayerCharacter) || DistanceSquared <= FMath::Square(DetectionRadius);
		if (bDetected && DistanceSquared < NearestDistanceSquared)
		{
			NearestPlayer = PlayerCharacter;
			NearestDistanceSquared = DistanceSquared;
		}
	}

	return NearestPlayer;
}

bool AYKAIPoliceController::IsTargetedByCloserPolice(const AActor* Actor) const
{
	const APawn* ControlledPawn = GetPawn();
	if (!Actor || !ControlledPawn)
	{
		return false;
	}

	const float DistanceSquared = FVector::DistSquared(ControlledPawn->GetActorLocation(), Actor->GetActorLocation());
	for (TActorIterator<AYKAIPoliceController> Iterator(GetWorld()); Iterator; ++Iterator)
	{
		const UBlackboardComponent* OtherBlackboard = *Iterator != this ? Iterator->GetBlackboardComponent() : nullptr;
		const APawn* OtherPawn = Iterator->GetPawn();
		//상태이상 중인 경찰은 쫓지 못해서 빼고 셈. 행동 트리가 멈춰 대상 값만 남아 있음
		if (OtherBlackboard && CanTarget(OtherPawn) && OtherBlackboard->GetValueAsObject(TEXT("TargetActor")) == Actor
			&& FVector::DistSquared(OtherPawn->GetActorLocation(), Actor->GetActorLocation()) < DistanceSquared)
		{
			return true;
		}
	}

	return false;
}

void AYKAIPoliceController::FindPathForMoveRequest(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const
{
	Super::FindPathForMoveRequest(MoveRequest, Query, OutPath);
	if (OutPath.IsValid())
	{
		//길 끝이 대상 발밑과 어긋나면 대상이 NavMesh 밖에 있는 것임. 못 가는 길로 표시해야 끝점에서 이동이 끝나고 벽 쪽으로 계속 걸어가지 않음
		if (FVector::DistSquared2D(OutPath->GetEndLocation(), Query.EndLocation) > FMath::Square(10.0f))
		{
			OutPath->SetIsPartial(true);
		}
		return;
	}

	//기본 탐색은 옆 50cm라 창틀 위 대상이나 계단 끝에 걸친 경찰은 NavMesh를 못 찾음. 옆 150cm까지 넓혀서 찾음
	const FVector SearchExtent(150.0f, 150.0f, 250.0f);
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation NavStart;
	FNavLocation NavGoal;
	if (!NavSys
		|| !NavSys->ProjectPointToNavigation(Query.StartLocation, NavStart, SearchExtent, Query.NavData.Get(), Query.QueryFilter)
		|| !NavSys->ProjectPointToNavigation(Query.EndLocation, NavGoal, SearchExtent, Query.NavData.Get(), Query.QueryFilter))
	{
		return;
	}

	FPathFindingQuery NavQuery(Query);
	NavQuery.StartLocation = NavStart.Location;
	NavQuery.EndLocation = NavGoal.Location;
	const FPathFindingResult Result = NavSys->FindPathSync(NavQuery);
	if (!Result.IsSuccessful() || !Result.Path.IsValid())
	{
		return;
	}

	//대상까지는 못 가는 길로 표시해야 끝점에서 이동이 끝나고 허공 쪽으로 더 걸어가지 않음
	Result.Path->SetIsPartial(true);
	OutPath = Result.Path;
}

void AYKAIPoliceController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!HasAuthority() || !IsValid(InPawn))
	{
		return;
	}

	//기본값은 5초 동안 못 움직여야 막힌 걸로 봐서 0.2초 간격 5번(1초)에 10cm도 못 가면 이동을 실패 처리함. 그러면 BT가 길을 다시 뽑음
	GetPathFollowingComponent()->SetBlockDetection(10.0f, 0.2f, 5);

	if (!IsValid(BehaviorTreeAsset) || !IsValid(BehaviorTreeAsset->BlackboardAsset))
	{
		UE_LOG(LogYKAIPolice, Warning, TEXT("Police controller needs a Behavior Tree with a Blackboard asset."));
		return;
	}

	//RunBehaviorTree가 트리에 연결된 Blackboard 컴포넌트도 준비함
	if (!RunBehaviorTree(BehaviorTreeAsset))
	{
		UE_LOG(LogYKAIPolice, Warning, TEXT("Police Behavior Tree could not start."));
	}
}
