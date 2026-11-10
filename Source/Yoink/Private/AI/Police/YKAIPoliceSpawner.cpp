#include "AI/Police/YKAIPoliceSpawner.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

void AYKAIPoliceSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoStart)
	{
		StartSpawning();
	}
}

void AYKAIPoliceSpawner::StartSpawning()
{
	if (!HasAuthority() || GetWorldTimerManager().IsTimerActive(SpawnTimer))
	{
		return;
	}

	if (!PoliceClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PoliceSpawner] %s needs a PoliceClass."), *GetName());
		return;
	}

	UpdateSpawn();
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &AYKAIPoliceSpawner::UpdateSpawn, 1.0f, true);
}

void AYKAIPoliceSpawner::UpdateSpawn()
{
	const AYKStealGameState* StealGameState = GetWorld()->GetGameState<AYKStealGameState>();
	const EYKPhase Phase = StealGameState ? StealGameState->GetCurrentPhase() : EYKPhase::NotStarted;
	const bool bLastDay = Phase == EYKPhase::ThirdDay || Phase == EYKPhase::ThirdNight;
	const int32 TargetCount = PoliceCount + (bLastDay ? LastDayExtraCount : 0);

	while (SpawnedCount < TargetCount && SpawnPolice())
	{
		++SpawnedCount;
	}
}

bool AYKAIPoliceSpawner::SpawnPolice()
{
	const UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavigationSystem)
	{
		return false;
	}

	//조건에 맞는 위치가 바로 안 뽑힐 수 있어서 몇 번 다시 뽑음
	for (int32 TryCount = 0; TryCount < 10; ++TryCount)
	{
		//스포너에서 갈 수 있는 곳만 뽑아서 지붕처럼 끊긴 NavMesh를 피함
		FNavLocation SpawnLocation;
		if (!NavigationSystem->GetRandomReachablePointInRadius(GetActorLocation(), 100000.0f, SpawnLocation) || !IsFarFromPlayers(SpawnLocation.Location))
		{
			continue;
		}

		//NavMesh 위치는 바닥이라 캡슐 절반만큼 올려서 만듦
		const float HalfHeight = PoliceClass->GetDefaultObject<AYKAIPoliceCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Location = SpawnLocation.Location + FVector::UpVector * HalfHeight;
		const FRotator Rotation(0.0f, FMath::FRandRange(-180.0f, 180.0f), 0.0f);

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		if (GetWorld()->SpawnActor<AYKAIPoliceCharacter>(PoliceClass, Location, Rotation, SpawnParameters))
		{
			return true;
		}
	}

	return false;
}

bool AYKAIPoliceSpawner::IsFarFromPlayers(const FVector& Location) const
{
	const float MinDistanceSquared = FMath::Square(MinPlayerDistance);

	for (TActorIterator<APlayerStart> Iterator(GetWorld()); Iterator; ++Iterator)
	{
		if (FVector::DistSquared(Location, Iterator->GetActorLocation()) < MinDistanceSquared)
		{
			return false;
		}
	}

	//마지막 날에는 게임 중에 생기므로 현재 플레이어 위치도 확인함
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APlayerController* PlayerController = Iterator->Get();
		const APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (PlayerPawn && FVector::DistSquared(Location, PlayerPawn->GetActorLocation()) < MinDistanceSquared)
		{
			return false;
		}
	}

	return true;
}
