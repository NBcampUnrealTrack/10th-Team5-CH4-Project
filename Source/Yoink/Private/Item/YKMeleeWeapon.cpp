// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKMeleeWeapon.h"

AYKMeleeWeapon::AYKMeleeWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKMeleeWeapon::Attack()
{
    if (!HasAuthority())
    {
        return;
    }

    if (!CanAttack())
    {
        return;
    }

    // 부모 클래스의 공격 처리
    // 현재는 내구도 소모를 담당
    Super::Attack();

    // 실제 근접 공격 판정은 추후 구현
}