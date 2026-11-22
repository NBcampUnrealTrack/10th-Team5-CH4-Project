// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKItemSpawnManager.generated.h"

class AYKBaseItem;

USTRUCT(BlueprintType)
struct FYKItemSpawnLimit
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	TSubclassOf<AYKBaseItem> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	int32 MaxSpawnCount = 0;
};


UCLASS()
class YOINK_API AYKItemSpawnManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AYKItemSpawnManager();

	// 아이템 스폰 요청
	AYKBaseItem* TrySpawnItem(TSubclassOf<AYKBaseItem> ItemClass, const FTransform& SpawnTransform, bool bIgnoreSpawnLimit = false);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

private:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (AllowPrivateAccess = "true"))
	TArray<FYKItemSpawnLimit> ItemSpawnLimits;

	UPROPERTY(Transient)
	TMap<UClass*, int32> SpawnedCounts;

	// 아이템의 최대 스폰 개수 검색
	const FYKItemSpawnLimit* FindSpawnLimit(TSubclassOf<AYKBaseItem> ItemClass) const;
};
