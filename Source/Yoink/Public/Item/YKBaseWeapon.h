// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Item/YKBaseItem.h"
#include "YKBaseWeapon.generated.h"

class UNiagaraSystem;
class USoundBase;
class USoundAttenuation;

/**
 * 
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class YOINK_API AYKBaseWeapon : public AYKBaseItem
{
	GENERATED_BODY()
	
public:
    AYKBaseWeapon();

    //들고 있거나 물리로 떨어지는 중이면 캐릭터를 통과하고, 바닥에 멈추면 일반 아이템처럼 막음
    void RefreshPawnCollision();

protected:
    //충돌 설정은 복제되지 않아서 클라이언트도 붙음·물리 상태를 받을 때 다시 맞춤
    virtual void OnRep_AttachmentReplication() override;
    virtual void OnRep_ReplicatedMovement() override;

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

    //맞은 대상에게 거는 상태이상임. 표에서 읽음
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    EYKStatusEffect HitStatusEffect = EYKStatusEffect::None;

    //상태이상을 건 대상의 맞은 자리에 띄울 파티클임. 무기 BP마다 지정하고 비어 있으면 띄우지 않음
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Effect")
    TObjectPtr<UNiagaraSystem> HitParticle;

    //상태이상을 건 대상의 맞은 자리에서 낼 효과음임. 무기 BP마다 지정하고 비어 있으면 내지 않음
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Effect")
    TObjectPtr<USoundBase> HitSound;

    //휘두르는 소리와 명중음의 거리 감쇠임
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Effect")
    TObjectPtr<USoundAttenuation> WeaponSoundAttenuation;

    //근접·원거리 구분임. 표에서 읽고 붙을 손 소켓을 고를 때 씀
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    EYKWeaponType WeaponType = EYKWeaponType::None;

    //든 사람 메시에서 이 무기만 붙을 소켓임. 무기마다 쥐는 위치가 달라서 캐릭터 메시에 소켓을 달고 에디터에서 맞춤
    //비어 있거나 캐릭터 메시에 이 소켓이 없으면 근접·원거리 기본 손 소켓에 붙음
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Socket")
    FName HandSocketName;

    //두 손으로 드는 무기인지임. 표에서 읽음
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
    bool bTwoHanded = false;

    //표의 무기 값을 변수에 옮김. 내구도는 서버에서만 가득 채움
    virtual void InitializeItemData() override;

    //표에서 읽은 행을 변수에 옮김. 사거리처럼 자식에만 있는 값은 자식이 이어서 읽음
    virtual void ApplyWeaponData(const FYKItemData& Data);

    //맞았는지 판정함. 확인·공격 간격은 Attack에서 끝낸 뒤에 불림. 내구도는 맞혔을 때 ConsumeHitDurability로 깎음
    virtual void PerformAttack() PURE_VIRTUAL(AYKBaseWeapon::PerformAttack, );

    //플레이어나 경찰을 맞혔을 때 내구도를 깎고, 더 칠 수 없으면 부숨
    void ConsumeHitDurability();

    //내구도가 다 닳은 무기를 손에서 놓고 없앰
    virtual void BreakWeapon();

    //무기를 든 액터임. 운반 컴포넌트가 캐릭터 메시에 붙여 두므로 붙은 대상을 찾음
    AActor* GetWielder() const;

    //맞은 대상에게 HitStatusEffect를 검. 상태이상 컴포넌트가 없는 대상은 무시하고 false를 돌려줌
    //상태이상 컴포넌트는 플레이어와 경찰에만 있어서 내구도를 깎을 대상인지도 이걸로 앎
    bool ApplyHitEffect(AActor* HitActor, const FVector& HitDirection) const;

public:
    //무기 없이도 같은 판정으로 효과를 검. 원거리 투사체처럼 무기가 이미 없어졌을 수 있는 경우에 씀
    //Attacker는 공격자 통계(결과 화면)에 쓰는 쏜 사람임
    static bool ApplyHitEffectTo(AActor* HitActor, const FVector& HitDirection, EYKStatusEffect Status, float Damage, AActor* Attacker);

protected:

    //판정 범위를 화면에 그림. 판정은 서버에서 하는데 서버 화면은 없어서 모든 클라이언트에 보냄. 기본은 꺼져 있고 yk.Weapon.Debug 1로 켬
    UFUNCTION(NetMulticast, Unreliable)
    void MC_DrawAttackDebug(FVector Start, FVector End, float Radius, bool bHit);

    //맞은 자리에 HitParticle을 띄우고 HitSound를 냄. 판정은 서버에서 해서 모든 클라이언트에 보냄
    UFUNCTION(NetMulticast, Unreliable)
    void MC_PlayHitEffect(FVector_NetQuantize Location);

private:
    //공격 간격이 지나면 다시 공격할 수 있게 함
    void EndAttackInterval();

    FTimerHandle AttackIntervalTimer;

public:

    // 공격 가능 여부 확인
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    virtual bool CanAttack() const;

    // 공격 처리
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void Attack();

    // 내구도 소모
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    virtual bool ConsumeDurability(float Amount);

    // 현재 내구도에 따른 아이템 가격 계산
    UFUNCTION(BlueprintPure, Category = "Weapon")
    int32 CalculateCurrentItemValue() const;

    virtual int32 GetCurrentItemValue() const override;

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

    //애니메이션 BP에서 두 손 모션을 고를 때 씀
    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool IsTwoHanded() const
    {
        return bTwoHanded;
    }

    //두 손 무기에서 왼손이 갈 월드 위치임. 무기 메시의 LeftHand 소켓 위치를 줌. 한 손 무기거나 소켓이 없으면 false
    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool GetLeftHandTarget(FVector& OutLocation) const;

    //든 사람 메시에서 붙을 소켓 이름임. 표의 무기 종류가 원거리면 왼손, 나머지는 None이라 운반 컴포넌트의 기본 무기 소켓(오른손)에 붙음
    virtual FName GetHandSocketName() const
    {
        return HandSocketName;
    }

    FName GetAttachSocketName() const
    {
        return WeaponType == EYKWeaponType::Ranged ? FName(TEXT("Weapon_L")) : NAME_None;
    }
    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;
};
