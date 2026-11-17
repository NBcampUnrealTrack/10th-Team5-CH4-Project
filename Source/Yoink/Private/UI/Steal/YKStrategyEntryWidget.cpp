// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Steal/YKStrategyEntryWidget.h"

#include "Components/TextBlock.h"
#include "GameFramework/PlayerState.h"


// 플레이어 정보 설정
void UYKStrategyEntryWidget::SetPlayerInfo(
    APlayerState* InPlayerState)
{
    if (!IsValid(InPlayerState))
    {
        if (PlayerNameText)
        {
            PlayerNameText->SetText(FText::FromString(TEXT("Unknown Player")));
        }

        return;
    }

    if (!PlayerNameText)
    {
        return;
    }

    // 실제 플레이어 이름 가져오기
    FString PlayerName = InPlayerState->GetPlayerName();

    // 이름이 없으면 임시 이름 생성
    if (PlayerName.IsEmpty())
    {
        PlayerName = FString::Printf(
            TEXT("Player %d"),
            InPlayerState->GetPlayerId() + 1
        );
    }

    PlayerNameText->SetText(
        FText::FromString(PlayerName)
    );
}


// 작전 선택 정보 설정
void UYKStrategyEntryWidget::SetStrategyText(
    const FText& InStrategyText)
{
    if (!StrategyText)
    {
        return;
    }

    StrategyText->SetText(InStrategyText);
}