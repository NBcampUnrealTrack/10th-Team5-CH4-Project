// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKBaseWeapon.h"
#include "Net/UnrealNetwork.h"

AYKBaseWeapon::AYKBaseWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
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

    ConsumeDurability(DurabilityCost);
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