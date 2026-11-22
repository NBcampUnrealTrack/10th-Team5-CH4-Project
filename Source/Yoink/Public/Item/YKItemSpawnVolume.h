// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/YKDataTables.h"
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


    // 초기 아이템 스폰
    void SpawnInitialItems(AYKItemSpawnManager* InSpawnManager,
        EYKPhase CurrentPhase = EYKPhase::NotStarted);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;


    // 아이템 스폰 영역
    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Spawn",  meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UBoxComponent> SpawnCollision;

    // 스폰 가능한 아이템 블루프린트 목록
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn")
    TArray<TSubclassOf<AYKBaseItem>> ItemClasses;

    //NotStarted면 게임 시작 때 생성함
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn")
    EYKPhase SpawnPhase = EYKPhase::NotStarted;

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

    // 스폰 관리자 탐색(1개 생성이라 필요없음)
    //void FindSpawnManager();

    // 바닥 탐색 최대 거리
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn",
        meta = (ClampMin = "100"))
    float FloorTraceDistance = 5000.0f;

private:
    //단계가 다시 시작돼도 중복 생성하지 않음
    bool bHasSpawnedInitialItems = false;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

protected:

    // 아이템 하나 생성
    AYKBaseItem* SpawnSingleItem(
        TSubclassOf<AYKBaseItem> ItemClass,
        bool bIgnoreSpawnLimit = false
    );

    // 아이템 생성 성공 시 호출되는 가상 함수
    virtual void OnItemSpawned(AYKBaseItem* SpawnedItem);
};
