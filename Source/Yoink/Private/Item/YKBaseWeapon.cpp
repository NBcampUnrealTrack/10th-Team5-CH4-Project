// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKBaseWeapon.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DataTable.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
//hud희중
#include "Core/Steal/YKStealGameState.h"
#include "GameFramework/PlayerState.h"

//판정 범위를 그릴지 정함. 평소에는 꺼 두고 확인할 때 콘솔에서 yk.Weapon.Debug 1로 켬
static TAutoConsoleVariable<int32> CVarYKWeaponDebug(TEXT("yk.Weapon.Debug"), 0,TEXT("1이면 무기 판정 범위를 화면에 그림"));

AYKBaseWeapon::AYKBaseWeapon()
{
    PrimaryActorTick.bCanEverTick = false;

    static ConstructorHelpers::FObjectFinder<USoundAttenuation> AttenuationAsset(TEXT("/Game/AYoink/Items/Weapons/Audio/ATT_YKWeaponSound.ATT_YKWeaponSound"));
    WeaponSoundAttenuation = AttenuationAsset.Object;
}

void AYKBaseWeapon::RefreshPawnCollision()
{
    //손에서 막 떨어진 무기가 캐릭터 캡슐과 겹쳐 튕기지 않게 낙하 중에도 통과시킴
    const bool bPassPawn = GetAttachParentActor() != nullptr || ItemMesh->IsSimulatingPhysics();
    ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, bPassPawn ? ECR_Ignore : ECR_Block);

    //들고 휘두르는 무기 메시가 래그돌로 쓰러진 몸을 물리적으로 밀어내지 않게 함. 맞는 판정은 판정 박스가 따로 맡음
    ItemMesh->SetCollisionResponseToChannel(ECC_PhysicsBody, GetAttachParentActor() ? ECR_Ignore : ECR_Block);
}

void AYKBaseWeapon::OnRep_AttachmentReplication()
{
    Super::OnRep_AttachmentReplication();
    RefreshPawnCollision();
}

void AYKBaseWeapon::OnRep_ReplicatedMovement()
{
    //부모에서 서버의 물리 시뮬레이션 여부를 먼저 맞춘 뒤에 확인함
    Super::OnRep_ReplicatedMovement();
    RefreshPawnCollision();
}

bool AYKBaseWeapon::CanAttack() const
{
    return bCanAttack && CurrentDurability >= DurabilityCost;
}

void AYKBaseWeapon::Attack()
{
    if (!HasAuthority())
    {
        return;
    }

    if (!CanAttack())
    {
        return;
    }

    //간격이 0이면 타이머가 걸리지 않아서 막지 않고 바로 다시 칠 수 있게 둠
    if (AttackInterval > 0.0f)
    {
        bCanAttack = false;
        GetWorldTimerManager().SetTimer(AttackIntervalTimer, this, &AYKBaseWeapon::EndAttackInterval, AttackInterval);
    }

    PerformAttack();
}

void AYKBaseWeapon::ConsumeHitDurability()
{
    ConsumeDurability(DurabilityCost);

    //남은 내구도로 더 칠 수 없으면 손에서 놓고 없앰. 소모량이 0인 무기는 여기에 걸리지 않음
    if (CurrentDurability < DurabilityCost)
    {
        BreakWeapon();
    }
}

void AYKBaseWeapon::BreakWeapon()
{
    //그냥 없애면 운반 컴포넌트에 들고 있는 상태가 남아서 먼저 놓게 함
    AActor* Wielder = GetWielder();
    if (UYKCarryComponent* CarryComponent = Wielder ? Wielder->FindComponentByClass<UYKCarryComponent>() : nullptr)
    {
        CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Cleanup);
    }

    Destroy();
}

void AYKBaseWeapon::EndAttackInterval()
{
    bCanAttack = true;
}

void AYKBaseWeapon::InitializeItemData()
{
    Super::InitializeItemData();

    const FYKItemData* Data = ItemDataTable ? ItemDataTable->FindRow<FYKItemData>(ItemID, TEXT("InitializeWeaponData")) : nullptr;
    if (Data)
    {
        ApplyWeaponData(*Data);
    }
}

void AYKBaseWeapon::ApplyWeaponData(const FYKItemData& Data)
{
    WeaponDamage = Data.WeaponDamage;
    AttackInterval = Data.AttackInterval;
    MaxDurability = Data.MaxDurability;
    DurabilityCost = Data.DurabilityCost;
    HitStatusEffect = Data.HitStatusEffect;
    WeaponType = Data.WeaponType;
    bTwoHanded = Data.bTwoHanded;

    //현재 내구도는 복제되는 값이라 서버에서만 채움
    if (HasAuthority())
    {
        CurrentDurability = MaxDurability;
    }
}

AActor* AYKBaseWeapon::GetWielder() const
{
    return GetAttachParentActor();
}

bool AYKBaseWeapon::GetLeftHandTarget(FVector& OutLocation) const
{
    static const FName LeftHandSocketName(TEXT("LeftHand"));
    if (!bTwoHanded || !ItemMesh->DoesSocketExist(LeftHandSocketName))
    {
        return false;
    }

    OutLocation = ItemMesh->GetSocketLocation(LeftHandSocketName);
    return true;
}

bool AYKBaseWeapon::ApplyHitEffect(AActor* HitActor, const FVector& HitDirection) const
{
    //나무숟가락은 주먹처럼 경찰에게 효과가 없음. 상태이상 컴포넌트는 플레이어와 경찰만 있어서 플레이어가 아니면 경찰임
    static const FName WoodSpoonId(TEXT("나무숟가락"));
    if (ItemID == WoodSpoonId && !Cast<AYKPlayerCharacter>(HitActor))
    {
        return false;
    }

    return ApplyHitEffectTo(HitActor, HitDirection, HitStatusEffect, WeaponDamage, GetWielder());
}

bool AYKBaseWeapon::ApplyHitEffectTo(AActor* HitActor, const FVector& HitDirection, EYKStatusEffect Status, float Damage, AActor* Attacker)
{
    //효과 없는 무기(뿅망치)는 맞힌 것으로만 셈. 상태이상·무적 없이 명중음만 남. 쓰러진 대상도 맞음
    if (Status == EYKStatusEffect::None)
    {
        return HitActor != nullptr;
    }

    //플레이어가 피격 무적 중이면 효과와 내구도 소모를 건너뜀
    AYKPlayerCharacter* HitPlayer = Cast<AYKPlayerCharacter>(HitActor);
    if (HitPlayer && HitPlayer->IsHitInvincible())
    {
        return false;
    }

    UYKStatusEffectComponent* StatusEffectComponent = HitActor ? HitActor->FindComponentByClass<UYKStatusEffectComponent>() : nullptr;
    //이미 상태이상에 걸린 대상은 효과가 다시 걸리지 않아서 맞힌 것으로 세지 않음. 내구도도 닳지 않음
    if (!StatusEffectComponent || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
    {
        return false;
    }

    //래그돌은 날아갈 방향과 세기가 필요해서 따로 부름
    if (Status == EYKStatusEffect::Ragdoll)
    {
        StatusEffectComponent->ApplyRagdoll(HitDirection, Damage);
    }
    else if (Status == EYKStatusEffect::Shocked)
    {
        //감전 시간은 상태이상 표가 아니라 캐릭터 수치에 있음. 플레이어가 아니면 기본값을 씀
        const float ShockSeconds = HitPlayer ? HitPlayer->GetCharacterStats().ShockDurationSeconds : FYKCharacterStatsRow().ShockDurationSeconds;
        StatusEffectComponent->ApplyStatusFor(Status, ShockSeconds);
    }
    else
    {
        StatusEffectComponent->ApplyStatus(Status);
    }

    if (HitPlayer)
    {
        HitPlayer->StartHitInvincibility();
    }

    //==================================
    // 희중 hud 관련 코드
    // 플레이어에게 상태이상을 적용한 경우 공격자 통계 증가
    if (HitPlayer)
    {
        if (AYKPlayerCharacter* AttackerPlayer =
            Cast<AYKPlayerCharacter>(Attacker))
        {
            if (AYKStealGameState* StealGameState =
                AttackerPlayer->GetWorld()->GetGameState<AYKStealGameState>())
            {
                StealGameState->AddPlayerStatusEffect(
                    AttackerPlayer->GetPlayerState<APlayerState>()
                );
            }
        }

    }
    //==================================
    return true;
}

bool AYKBaseWeapon::ConsumeDurability(float Amount)
{
    if (!HasAuthority() || Amount <= 0.0f)
    {
        return false;
    }

    if (CurrentDurability < Amount)
    {
        return false;
    }

    CurrentDurability = FMath::Clamp(
        CurrentDurability - Amount,
        0.0f,
        MaxDurability
    );

    ForceNetUpdate();

    return true;
}

void AYKBaseWeapon::MC_DrawAttackDebug_Implementation(FVector Start, FVector End, float Radius, bool bHit)
{
#if ENABLE_DRAW_DEBUG
    if (CVarYKWeaponDebug.GetValueOnGameThread() == 0)
    {
        return;
    }

    //맞았으면 초록, 안 맞았으면 빨강으로 2초 동안 보여 줌
    const FColor Color = bHit ? FColor::Green : FColor::Red;
    DrawDebugLine(GetWorld(), Start, End, Color, false, 2.0f, 0, 2.0f);
    if (Radius > 0.0f)
    {
        //구가 지나간 범위는 눕힌 캡슐 모양임
        const FVector Center = (Start + End) * 0.5f;
        const float HalfHeight = FVector::Dist(Start, End) * 0.5f + Radius;
        DrawDebugCapsule(GetWorld(), Center, HalfHeight, Radius, FRotationMatrix::MakeFromZ(End - Start).ToQuat(), Color, false, 2.0f);
    }
#endif
}

void AYKBaseWeapon::MC_PlayHitEffect_Implementation(FVector_NetQuantize Location)
{
    //데디 서버는 화면과 스피커가 없어서 건너뜀
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    if (HitParticle)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitParticle, Location);
    }
    if (HitSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, HitSound, Location, 1.0f, 1.0f, 0.0f, WeaponSoundAttenuation);
    }
}

int32 AYKBaseWeapon::CalculateCurrentItemValue() const
{
    if (MaxDurability <= 0.0f)
    {
        return 0;
    }

    const float DurabilityRatio =
        FMath::Clamp(CurrentDurability / MaxDurability, 0.0f, 1.0f);

    return FMath::RoundToInt(ItemValue * DurabilityRatio);
}

int32 AYKBaseWeapon::GetCurrentItemValue() const
{
    return CalculateCurrentItemValue();
}

float AYKBaseWeapon::GetCurrentDurability() const
{
    return CurrentDurability;
}

void AYKBaseWeapon::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AYKBaseWeapon, CurrentDurability);
}