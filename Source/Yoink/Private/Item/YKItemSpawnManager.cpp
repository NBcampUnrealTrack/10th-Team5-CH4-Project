// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKItemSpawnManager.h"
#include "Item/YKBaseItem.h"

// Sets default values
AYKItemSpawnManager::AYKItemSpawnManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

AYKBaseItem* AYKItemSpawnManager::TrySpawnItem(
    TSubclassOf<AYKBaseItem> ItemClass,
    const FTransform& SpawnTransform,
    bool bIgnoreSpawnLimit)
{
    // 서버에서만 실행
    if (!HasAuthority())
    {
        return nullptr;
    }

    if (!IsValid(GetWorld()) || !ItemClass)
    {
        return nullptr;
    }

    // 최대 스폰 개수 검색
    const FYKItemSpawnLimit* Limit = FindSpawnLimit(ItemClass);

    // 제한을 무시하지 않는 경우에만 제한 정보 필요
    if (!bIgnoreSpawnLimit && !Limit)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Item spawn limit not found: %s"),
            *ItemClass->GetName());

        return nullptr;
    }

    const UClass* ItemClassKey = ItemClass.Get();

    // 최대 개수 검사
    if (!bIgnoreSpawnLimit)
    {
        const int32 CurrentCount = SpawnedCounts.FindRef(
            const_cast<UClass*>(ItemClassKey)
        );

        if (CurrentCount >= Limit->MaxSpawnCount)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("Item spawn limit reached: %s"),
                *ItemClass->GetName());

            return nullptr;
        }
    }

    // 실제 아이템 생성
    AYKBaseItem* SpawnedItem =
        GetWorld()->SpawnActor<AYKBaseItem>(
            ItemClass,
            SpawnTransform
        );

    if (!IsValid(SpawnedItem))
    {
        return nullptr;
    }

    // 일반 스폰만 개수 관리
    if (!bIgnoreSpawnLimit)
    {
        SpawnedCounts.FindOrAdd(
            const_cast<UClass*>(ItemClassKey)
        )++;

        UE_LOG(LogTemp, Log,
            TEXT("Item spawned: %s | Count: %d / %d"),
            *ItemClass->GetName(),
            SpawnedCounts.FindRef(
                const_cast<UClass*>(ItemClassKey)
            ),
            Limit->MaxSpawnCount);
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("Persistent item spawned: %s"),
            *ItemClass->GetName());
    }

    return SpawnedItem;
}

// Called when the game starts or when spawned
void AYKItemSpawnManager::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void AYKItemSpawnManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

const FYKItemSpawnLimit* AYKItemSpawnManager::FindSpawnLimit(TSubclassOf<AYKBaseItem> ItemClass) const
{
    if (!ItemClass)
    {
        return nullptr;
    }

    for (const FYKItemSpawnLimit& Limit : ItemSpawnLimits)
    {
        if (Limit.ItemClass == ItemClass)
        {
            return &Limit;
        }
    }

    return nullptr;
}

