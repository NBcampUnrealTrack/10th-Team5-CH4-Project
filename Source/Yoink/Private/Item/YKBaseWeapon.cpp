// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKBaseWeapon.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"

AYKBaseWeapon::AYKBaseWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKBaseWeapon::OnRep_ItemState()
{
    Super::OnRep_ItemState();

    //손에 든 무기가 다른 캐릭터의 이동을 막지 않도록 메시의 Pawn 응답만 바꾼다.
    if (ItemState == EYKItemState::Carried)
    {
        if (!PawnResponseBeforeCarry.IsSet())
        {
            PawnResponseBeforeCarry = ItemMesh->GetCollisionResponseToChannel(ECC_Pawn);
            ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
        }
    }
    else if (PawnResponseBeforeCarry.IsSet())
    {
        ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, PawnResponseBeforeCarry.GetValue());
        PawnResponseBeforeCarry.Reset();
    }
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