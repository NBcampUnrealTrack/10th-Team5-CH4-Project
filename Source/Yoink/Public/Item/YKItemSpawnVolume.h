// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKItemSpawnVolume.generated.h"

class UBoxComponent;
class AYKBaseItem;
class AYKItemSpawnManager;

UCLASS()
class YOINK_API AYKItemSpawnVolume : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AYKItemSpawnVolume();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

    // 아이템 스폰 영역
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Spawn")
    TObjectPtr<UBoxComponent> SpawnCollision;

    // 스폰 가능한 아이템 블루프린트 목록
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn")
    TArray<TSubclassOf<AYKBaseItem>> ItemClasses;

    // 최소 스폰 개수
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn",
        meta = (ClampMin = "0"))
    int32 MinSpawnCount = 1;

    // 최대 스폰 개수
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn",
        meta = (ClampMin = "0"))
    int32 MaxSpawnCount = 8;

    // 아이템 스폰 관리자
    UPROPERTY(Transient)
    TObjectPtr<AYKItemSpawnManager> SpawnManager;

    // 스폰 관리자 탐색
    void FindSpawnManager();
public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
