// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/UseAble/YKDrinkItem.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Components/YKCarryComponent.h"

bool AYKDrinkItem::UseItem(AYKPlayerCharacter* Player)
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

    // 이동 컴포넌트 확인
    UYKCharacterMovementComponent* Movement =
        Cast<UYKCharacterMovementComponent>(Player->GetCharacterMovement());

    if (!IsValid(Movement))
    {
        return false;
    }

    // 아이템 파괴 전에 효과값 보관
    const float LocalSpeedMultiplier = SpeedMultiplier;
    const float LocalBuffDuration = BuffDuration;

    // 소비 처리
    if (!Carry->ConsumeCarriedItem(this))
    {
        return false;
    }

    // 이동 속도 버프 적용
    Movement->ApplyMoveSpeedBuff(SpeedMultiplier, BuffDuration);

    return true;
}