#include "AI/Police/YKAIPoliceSpawner.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "AI/Navigation/NavQueryFilter.h"
#include "Components/CapsuleComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "NavAreas/NavArea_Null.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
	FCollisionShape GetPoliceCapsuleShape(const UCapsuleComponent& Capsule)
	{
		if (Capsule.IsTemplate())
		{
			//등록 전 기본 객체는 월드 배율 대신 루트의 저장된 상대 배율로 계산함
			const FVector Scale = Capsule.GetRelativeScale3D();
			return FCollisionShape::MakeCapsule(Capsule.GetUnscaledCapsuleRadius() * FMath::Min(Scale.X, Scale.Y),
				Capsule.GetUnscaledCapsuleHalfHeight() * Scale.Z);
		}
		return FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
	}

	FSharedConstNavQueryFilter MakePoliceSpawnFilter(const ANavigationData& NavData)
	{
		const FSharedConstNavQueryFilter BaseFilter = NavData.GetDefaultQueryFilter();
		if (!BaseFilter.IsValid() || !BaseFilter->GetImplementation())
		{
			return nullptr;
		}
		FSharedNavQueryFilter Filter = BaseFilter->GetCopy();
		if (!Filter.IsValid() || !Filter->GetImplementation())
		{
			return nullptr;
		}
		TArray<FSupportedAreaData> Areas;
		NavData.GetSupportedAreas(Areas);
		for (const FSupportedAreaData& Area : Areas)
		{
			//Obstacle도 스폰에서 제외하고 공유 기본 필터는 바꾸지 않음
			if (Area.AreaClass && Area.AreaID >= 0 && Area.AreaID <= MAX_uint8
				&& (Area.AreaClass->IsChildOf(UNavArea_Null::StaticClass()) || Area.AreaClass->IsChildOf(UNavArea_Obstacle::StaticClass())))
			{
				Filter->SetExcludedArea(static_cast<uint8>(Area.AreaID));
			}
		}
		return Filter;
	}

	bool HasPoliceSpawnClearance(UWorld& World, const FVector& Center, const FQuat& Rotation,
		const UCapsuleComponent& Capsule, const UCharacterMovementComponent& Movement, const AActor* IgnoredActor)
	{
		if (!Capsule.IsQueryCollisionEnabled())
		{
			return false;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PoliceSpawnClearance), false, IgnoredActor);
		const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
		const FCollisionShape Shape = GetPoliceCapsuleShape(Capsule);
		if (World.OverlapBlockingTestByChannel(Center, Rotation, Capsule.GetCollisionObjectType(), Shape, Params, Responses))
		{
			return false;
		}
		//NavMesh가 남아 있어도 실제 캡슐 아래에 걸을 수 있는 바닥이 있어야 함
		FHitResult Floor;
		return World.SweepSingleByChannel(Floor, Center,
			Center - FVector::UpVector * (Movement.MaxStepHeight + 5.0f), Rotation,
			Capsule.GetCollisionObjectType(), Shape, Params, Responses) && Movement.IsWalkable(Floor);
	}
}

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

void AYKAIPoliceSpawner::StopSpawning()
{
	if (!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(SpawnTimer);

	for (TActorIterator<AYKAIPoliceCharacter> It(GetWorld()); It; ++It)
	{
		AYKAIPoliceCharacter* Police = *It;
		if (Police->GetOwner() != this)
		{
			continue;
		}
		//AI 컨트롤러는 경찰이 없어져도 남아서 같이 없앰
		if (AController* PoliceController = Police->GetController())
		{
			PoliceController->Destroy();
		}
		Police->Destroy();
	}
}

void AYKAIPoliceSpawner::UpdateSpawn()
{
	if (!HasAuthority())
	{
		return;
	}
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
	if (!HasAuthority() || !PoliceClass)
	{
		return false;
	}
	const UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavigationSystem || UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))
	{
		return false;
	}
	const AYKAIPoliceCharacter* PoliceTemplate = PoliceClass->GetDefaultObject<AYKAIPoliceCharacter>();
	const UCapsuleComponent* Capsule = PoliceTemplate->GetCapsuleComponent();
	const UCharacterMovementComponent* Movement = PoliceTemplate->GetCharacterMovement();
	const FCollisionShape Shape = GetPoliceCapsuleShape(*Capsule);
	const float HalfHeight = Shape.GetCapsuleHalfHeight();
	FNavAgentProperties Agent = PoliceTemplate->GetNavAgentPropertiesRef();
	Agent.AgentRadius = FMath::Max(Agent.AgentRadius, Shape.GetCapsuleRadius());
	Agent.AgentHeight = FMath::Max(Agent.AgentHeight, HalfHeight * 2.0f);
	ANavigationData* NavData = NavigationSystem->GetNavDataForProps(Agent, GetActorLocation());
	if (!Cast<ARecastNavMesh>(NavData))
	{
		return false;
	}
	const FSharedConstNavQueryFilter Filter = MakePoliceSpawnFilter(*NavData);
	if (!Filter.IsValid())
	{
		return false;
	}
	const FVector Extent(5.0f, 5.0f, HalfHeight + Movement->MaxStepHeight);
	const auto IsOnNavigation = [&](const FVector& Feet)
	{
		FNavLocation Projected;
		return NavigationSystem->ProjectPointToNavigation(Feet, Projected, Extent, NavData, Filter)
			&& FVector::DistSquared2D(Feet, Projected.Location) <= FMath::Square(5.0f)
			&& FMath::Abs(Feet.Z - Projected.Location.Z) <= Movement->MaxStepHeight;
	};
	FNavLocation StartLocation;
	//스포너 시작점도 같은 NavData와 제외 필터로 확인함
	if (!NavigationSystem->ProjectPointToNavigation(GetActorLocation(), StartLocation, Extent, NavData, Filter)
		|| FVector::DistSquared2D(GetActorLocation(), StartLocation.Location) > FMath::Square(5.0f)
		|| FMath::Abs(GetActorLocation().Z - StartLocation.Location.Z) > Extent.Z)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[PoliceSpawner] %s is not on allowed navigation; retrying later."), *GetName());
		return false;
	}

	//조건에 맞는 위치가 바로 안 뽑힐 수 있어서 몇 번 다시 뽑음
	for (int32 TryCount = 0; TryCount < 10; ++TryCount)
	{
		//스포너에서 갈 수 있는 곳만 뽑아서 지붕처럼 끊긴 NavMesh를 피함
		FNavLocation SpawnLocation;
		if (!NavigationSystem->GetRandomReachablePointInRadius(StartLocation.Location, 100000.0f, SpawnLocation, NavData, Filter)
			|| !IsFarFromPlayers(SpawnLocation.Location))
		{
			continue;
		}

		//NavMesh 위치는 바닥이라 캡슐 절반만큼 올려서 만듦
		const FVector Location = SpawnLocation.Location + FVector::UpVector * (HalfHeight + 2.0f);
		const FRotator Rotation(0.0f, FMath::FRandRange(-180.0f, 180.0f), 0.0f);
		if (!HasPoliceSpawnClearance(*GetWorld(), Location, Rotation.Quaternion(), *Capsule, *Movement, this))
		{
			continue;
		}

		FActorSpawnParameters SpawnParameters;
		//충돌 조정으로 금지 구역에 밀려나지 않게 빈 위치에서만 만듦
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
		//경기가 끝날 때 이 스포너가 만든 경찰만 찾아 없애려고 주인으로 둠
		SpawnParameters.Owner = this;
		if (AYKAIPoliceCharacter* Police = GetWorld()->SpawnActor<AYKAIPoliceCharacter>(PoliceClass, Location, Rotation, SpawnParameters))
		{
			const UCapsuleComponent* SpawnedCapsule = Police->GetCapsuleComponent();
			const FVector Feet = SpawnedCapsule->GetComponentLocation() - FVector::UpVector * SpawnedCapsule->GetScaledCapsuleHalfHeight();
			//BP 생성 과정에서 위치나 캡슐 크기가 바뀐 경우도 실제 결과로 다시 확인함
			if (!IsOnNavigation(Feet) || !IsFarFromPlayers(Feet)
				|| !HasPoliceSpawnClearance(*GetWorld(), SpawnedCapsule->GetComponentLocation(), SpawnedCapsule->GetComponentQuat(),
					*SpawnedCapsule, *Police->GetCharacterMovement(), Police))
			{
				Police->Destroy();
				continue;
			}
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
