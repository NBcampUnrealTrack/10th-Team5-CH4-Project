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

    virtual void ApplyWeaponData(const FYKItemData& Data) override;

    //판정 차례가 오면 Fire를 부름
    virtual void PerformAttack() override;

public:

    //평지에서 사거리쯤에 떨어지도록 위로 띄우는 발사 방향을 구함. 중력이 0이면 정면 그대로
    FVector CalculateLaunchDirection(const FVector& Start, const FVector& Forward, float Speed, float GravityScale) const;

    // 실제 발사 동작
    UFUNCTION(BlueprintCallable, Category = "Weapon|Ranged")
    virtual void Fire();

    FORCEINLINE float GetAttackRange() const
    {
        return AttackRange;
    }

    //쏘는 모션 중이면 발사 소켓을 줌. 아니면 HandSocketName을 줌
    virtual FName GetHandSocketName() const override
    {
        return bFiring && !FireSocketName.IsNone() ? FireSocketName : Super::GetHandSocketName();
    }

    //서버에서 쏘는 모션을 시작·끝낼 때 부름. 붙는 소켓은 액터 붙음 복제로 클라이언트에 감
    void SetFiring(bool bInFiring)
    {
        bFiring = bInFiring;
    }

protected:
    //쏘는 모션 동안 붙을 캐릭터 메시 소켓임. 비어 있으면 쏠 때도 평소 소켓을 씀
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Socket")
    FName FireSocketName;

private:
    bool bFiring = false;
};
