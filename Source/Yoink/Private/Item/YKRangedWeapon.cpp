// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKRangedWeapon.h"

AYKRangedWeapon::AYKRangedWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKRangedWeapon::Attack()
{
    if (!HasAuthority())
    {
        return;
    }

    if (!CanAttack())
    {
        return;
    }

    // 부모 클래스의 내구도 소모
    Super::Attack();

    // 실제 발사 동작
    Fire();
}

void AYKRangedWeapon::Fire()
{
    // 개별 원거리 무기에서 구현
}