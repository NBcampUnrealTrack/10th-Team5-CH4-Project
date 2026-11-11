// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKItemSpawnVolume.h"
#include "Components/BoxComponent.h"
#include "Item/YKItemSpawnManager.h"
#include "EngineUtils.h"

// Sets default values
AYKItemSpawnVolume::AYKItemSpawnVolume()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

    SpawnCollision = CreateDefaultSubobject<UBoxComponent>(
        TEXT("SpawnCollision")
    );

    SetRootComponent(SpawnCollision);

    SpawnCollision->SetBoxExtent(FVector(300.0f, 300.0f, 150.0f));

    SpawnCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

}

// Called when the game starts or when spawned
void AYKItemSpawnVolume::BeginPlay()
{
	Super::BeginPlay();
	
}

void AYKItemSpawnVolume::FindSpawnManager()
{

    if (!HasAuthority())
    {
        return;
    }

    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    AYKItemSpawnManager* FoundManager = nullptr;
    int32 ManagerCount = 0;

    for (TActorIterator<AYKItemSpawnManager> It(World); It; ++It)
    {
        FoundManager = *It;
        ++ManagerCount;
    }

    // Manager가 없거나 여러 개 존재하는 경우
    if (ManagerCount != 1)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("ItemSpawnManager count is invalid: %d"),
            ManagerCount
        );

        SpawnManager = nullptr;
        return;
    }

    SpawnManager = FoundManager;

    UE_LOG(
        LogTemp,
        Log,
        TEXT("SpawnManager connected: %s"),
        *GetNameSafe(SpawnManager)
    );
}

// Called every frame
void AYKItemSpawnVolume::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}
