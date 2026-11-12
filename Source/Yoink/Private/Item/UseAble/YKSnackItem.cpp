// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/UseAble/YKSnackItem.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/YKStaminaComponent.h"
#include "Components/YKCarryComponent.h"


bool AYKSnackItem::UseItem(AYKPlayerCharacter* Player)
{
    // 서버와 플레이어 유효성 검사
    if (!HasAuthority() || !IsValid(Player))
    {
        return false;
    }

    // 실제 운반 중인 아이템인지 확인
    if (Player->GetCarriedItem() != this ||
        ItemState != EYKItemState::Carried)
    {
        return false;
    }

    // 운반 컴포넌트 확인
    UYKCarryComponent* Carry = Player->FindComponentByClass<UYKCarryComponent>();

    if (!IsValid(Carry))
    {
        return false;
    }


    // 스태미나 컴포넌트 확인
    UYKStaminaComponent* Stamina = Player->FindComponentByClass<UYKStaminaComponent>();

    if (!IsValid(Stamina))
    {
        return false;
    }

    // 스태미나 회복
    if (!Stamina->RestoreStamina(StaminaRestoreAmount))
    {
        return false;
    }

    // 소비 처리
    return Carry->ConsumeCarriedItem(this);
}