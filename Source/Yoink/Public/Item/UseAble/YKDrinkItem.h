// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseItem.h"
#include "YKDrinkItem.generated.h"

/**
 * 
 */
UCLASS()
class YOINK_API AYKDrinkItem : public AYKBaseItem
{
	GENERATED_BODY()
	
public:
    // 이동 속도 증가 배율
    UPROPERTY(EditDefaultsOnly, Category = "Consumable|Drink", meta = (ClampMin = "1.0"))
    float SpeedMultiplier = 1.3f;

    // 버프 지속시간
    UPROPERTY(EditDefaultsOnly, Category = "Consumable|Drink", meta = (ClampMin = "0.1"))
    float BuffDuration = 5.0f;

    // 아이템 사용
    virtual bool UseItem(AYKPlayerCharacter* Player) override;
};
