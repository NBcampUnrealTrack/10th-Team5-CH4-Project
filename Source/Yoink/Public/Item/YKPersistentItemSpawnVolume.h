// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKItemSpawnVolume.h"
#include "YKPersistentItemSpawnVolume.generated.h"

class UPrimitiveComponent;
class AYKBaseItem;

UCLASS()
class YOINK_API AYKPersistentItemSpawnVolume : public AYKItemSpawnVolume
{
	GENERATED_BODY()
	
public:
    AYKPersistentItemSpawnVolume();

protected:

    virtual void BeginPlay() override;

    // 아이템 생성 성공 시 추적 등록
    virtual void OnItemSpawned(AYKBaseItem* SpawnedItem) override;

    // 아이템이 영역 밖으로 나갔을 때
    UFUNCTION()
    void OnItemEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComp,
        int32 OtherBodyIndex
    );

    // 추적 중인 아이템이 파괴됐을 때
    UFUNCTION()
    void OnTrackedItemDestroyed(AActor* DestroyedActor);

private:

    // 초기 아이템 생성
    void SpawnInitialItems();

    // 아이템 하나 직접 생성
    AYKBaseItem* SpawnItemDirect(
        TSubclassOf<AYKBaseItem> ItemClass
    );

    // 동일한 종류의 아이템 재생성
    void RespawnItem(TSubclassOf<AYKBaseItem> ItemClass);

    // 이 볼륨이 생성한 아이템 추적
    TMap<TWeakObjectPtr<AYKBaseItem>, TSubclassOf<AYKBaseItem>> TrackedItems;
};
