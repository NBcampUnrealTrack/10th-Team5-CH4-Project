// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseWeapon.h"
#include "YKMeleeWeapon.generated.h"

class UAnimInstance;
class UAnimMontage;
class UBoxComponent;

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

    //칼날 판정 범위임. 무기 BP마다 크기·위치를 칼날에 맞춤. 휘두르는 동안 서버에서만 켬
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Melee")
    TObjectPtr<UBoxComponent> HitCollision;

    //칼날 박스를 칼 메시를 감싸는 상자 크기로 맞춤. 에디터 뷰포트에서도 맞춰진 크기가 보임
    virtual void OnConstruction(const FTransform& Transform) override;

    virtual void BeginPlay() override;

    //칼날 콜리전을 켜고 든 사람의 휘두르는 모션이 끝나면 끔. 켜져 있는 동안 닿은 대상을 모두 맞힘
    virtual void PerformAttack() override;

    //휘두르는 중이면 마지막 판정이 끝난 뒤에 부숨
    virtual void BreakWeapon() override;

private:
    //칼날에 닿은 대상에게 상태이상을 검. 한 번 휘두를 때 같은 대상은 한 번만 맞힘
    UFUNCTION()
    void OnHitCollisionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    //든 사람의 모션이 끝나거나 끊기면 판정을 끝냄
    UFUNCTION()
    void OnWielderMontageEnded(UAnimMontage* Montage, bool bInterrupted);

    //판정을 끝내고, 내구도가 다 닳았으면 미뤄 둔 부수기를 함
    void FinishSwing();

    //칼날 콜리전을 끄고 맞힌 대상 목록과 모션 알림 연결을 비움
    void EndHitWindow();

    //이번에 휘두를 때 이미 맞힌 대상임
    TSet<TWeakObjectPtr<AActor>> HitActors;

    //모션 끝 알림을 연결해 둔 AnimInstance임. 무기를 다른 사람이 주워도 이전 사람 모션에 반응하지 않게 끊을 때 씀
    TWeakObjectPtr<UAnimInstance> WielderAnimInstance;
};
