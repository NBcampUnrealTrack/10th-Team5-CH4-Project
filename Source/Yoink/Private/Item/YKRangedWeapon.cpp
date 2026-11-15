// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKRangedWeapon.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"

AYKRangedWeapon::AYKRangedWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKRangedWeapon::ApplyWeaponData(const FYKItemData& Data)
{
    Super::ApplyWeaponData(Data);

    AttackRange = Data.AttackRange;
}

void AYKRangedWeapon::PerformAttack()
{
    // 실제 발사 동작
    Fire();
}

void AYKRangedWeapon::Fire()
{
    const APawn* Wielder = Cast<APawn>(GetWielder());
    if (!Wielder)
    {
        return;
    }

    //조준 방향은 컨트롤러 회전에서 가져옴. 위아래 조준도 서버에 전달돼 있음
    const FVector Start = Wielder->GetActorLocation();
    const FVector Direction = Wielder->GetBaseAimRotation().Vector();

    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(Wielder);

    //캐릭터 캡슐은 Visibility 채널을 무시해서 Pawn 채널로 쏨
    const FVector End = Start + Direction * AttackRange;
    FHitResult Hit;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);

    //막힌 곳까지만 선을 그림. 초록이어도 벽에 막힌 것일 수 있음
    //내구도가 다 닳으면 바로 없어져서 선을 먼저 그림
    MC_DrawAttackDebug(Start, bHit ? Hit.ImpactPoint : End, 0.0f, bHit);

    if (bHit && ApplyHitEffect(Hit.GetActor(), Direction))
    {
        //내구도가 다 닳으면 바로 없어져서 파티클을 먼저 보냄
        MC_PlayHitParticle(Hit.ImpactPoint);
        ConsumeHitDurability();
    }
}
