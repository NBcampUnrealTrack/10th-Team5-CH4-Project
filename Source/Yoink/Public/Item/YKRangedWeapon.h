// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseWeapon.h"
#include "YKRangedWeapon.generated.h"

/**
 * 
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class YOINK_API AYKRangedWeapon : public AYKBaseWeapon
{
	GENERATED_BODY()
	
public:
    AYKRangedWeapon();

protected:

    // 원거리 공격 최대 사거리
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Ranged")
    float AttackRange = 1000.0f;

public:

    // 원거리 공격
    virtual void Attack() override;

    // 실제 발사 동작
    UFUNCTION(BlueprintCallable, Category = "Weapon|Ranged")
    virtual void Fire();

    FORCEINLINE float GetAttackRange() const
    {
        return AttackRange;
    }
};
