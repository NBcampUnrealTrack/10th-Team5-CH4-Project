// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseItem.h"
#include "YKBaseWeapon.generated.h"

/**
 * 
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class YOINK_API AYKBaseWeapon : public AYKBaseItem
{
	GENERATED_BODY()
	
public:
    AYKBaseWeapon();

protected:

    // 무기 공격력
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    float WeaponDamage = 0.0f;

    // 공격 간격
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    float AttackInterval = 1.0f;

    // 공격 가능 여부
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    bool bCanAttack = true;

    // 최대 내구도
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Durability")
    float MaxDurability = 100.0f;

    // 현재 내구도
    UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon|Durability")
    float CurrentDurability = 100.0f;

    // 공격 한 번당 소모되는 내구도
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Durability")
    float DurabilityCost = 1.0f;

public:

    // 공격 가능 여부 확인
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    virtual bool CanAttack() const;

    // 공격 처리
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    virtual void Attack();

    // 내구도 소모
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    virtual bool ConsumeDurability(float Amount);

    // 현재 내구도에 따른 아이템 가격 계산
    UFUNCTION(BlueprintPure, Category = "Weapon")
    int32 CalculateCurrentItemValue() const;

    // 내구도 확인
    UFUNCTION(BlueprintPure, Category = "Weapon")
    float GetCurrentDurability() const;

    FORCEINLINE float GetMaxDurability() const
    {
        return MaxDurability;
    }

    FORCEINLINE float GetWeaponDamage() const
    {
        return WeaponDamage;
    }

    FORCEINLINE float GetAttackInterval() const
    {
        return AttackInterval;
    }

    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;
protected:
    virtual void OnRep_ItemState() override;

private:
    TOptional<ECollisionResponse> PawnResponseBeforeCarry;
};
