// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKMeleeWeapon.h"

#include "Engine/World.h"

AYKMeleeWeapon::AYKMeleeWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKMeleeWeapon::ApplyWeaponData(const FYKItemData& Data)
{
    Super::ApplyWeaponData(Data);

    AttackRange = Data.AttackRange;
    //AttackRadius = Data.AttackRadius;
}

void AYKMeleeWeapon::PerformAttack()
{
    AActor* Wielder = GetWielder();
    if (!Wielder)
    {
        return;
    }

    const FVector Start = Wielder->GetActorLocation();
    const FVector Forward = Wielder->GetActorForwardVector();

    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(Wielder);

    const FVector End = Start + Forward * AttackRange;
    bool bHit = false;

    //데디 서버는 뼈 위치를 갱신하지 않아 무기 콜리전 대신 앞쪽의 폰을 훑어서 찾음. 벽 옆에서 휘둘러도 구가 벽에 걸리지 않게 폰만 찾음
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(AttackRadius), Params);
    for (const FHitResult& Hit : Hits)
    {
        AActor* HitActor = Hit.GetActor();
        if (!HitActor)
        {
            continue;
        }

        //벽 너머 대상은 맞지 않게 든 사람과 대상 사이가 막혔는지 확인함
        FCollisionQueryParams SightParams = Params;
        SightParams.AddIgnoredActor(HitActor);
        if (!GetWorld()->LineTraceTestByChannel(Start, HitActor->GetActorLocation(), ECC_Visibility, SightParams))
        {
            //가장 먼저 닿은 대상 하나만 맞힘
            ApplyHitEffect(HitActor, Forward);
            bHit = true;
            break;
        }
    }

    MC_DrawAttackDebug(Start, End, AttackRadius, bHit);
}
