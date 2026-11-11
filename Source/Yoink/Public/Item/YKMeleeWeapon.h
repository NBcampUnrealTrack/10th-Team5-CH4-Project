// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseWeapon.h"
#include "YKMeleeWeapon.generated.h"

/**
 * 
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class YOINK_API AYKMeleeWeapon : public AYKBaseWeapon
{
	GENERATED_BODY()
	
public:
    AYKMeleeWeapon();

protected:

    // 근접 공격 사거리
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Melee")
    float AttackRange = 150.0f;

    // 근접 공격 판정 반경
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Melee")
    float AttackRadius = 50.0f;

    virtual void ApplyWeaponData(const FYKItemData& Data) override;

    //든 사람 앞쪽을 구 모양으로 훑어 가장 먼저 닿은 대상 하나를 맞힘
    virtual void PerformAttack() override;

public:

    FORCEINLINE float GetAttackRange() const
    {
        return AttackRange;
    }

    FORCEINLINE float GetAttackRadius() const
    {
        return AttackRadius;
    }
};
