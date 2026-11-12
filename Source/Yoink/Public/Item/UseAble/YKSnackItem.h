// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseItem.h"
#include "YKSnackItem.generated.h"

/**
 * 
 */
UCLASS()
class YOINK_API AYKSnackItem : public AYKBaseItem
{
	GENERATED_BODY()

public:
    // 스태미나 회복량
    UPROPERTY(EditDefaultsOnly, Category = "Consumable|Snack", meta = (ClampMin = "0.0"))
    float StaminaRestoreAmount = 30.0f;

    // 아이템 사용
    virtual bool UseItem(AYKPlayerCharacter* Player) override;
	
};
