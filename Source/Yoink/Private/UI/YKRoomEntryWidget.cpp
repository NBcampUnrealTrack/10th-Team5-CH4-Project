// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKRoomEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"

void UYKRoomEntryWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (JoinButton)
    {
        JoinButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKRoomEntryWidget::OnJoinClicked
        );
    }

    if (GetGameInstance())
    {
        SessionSubsystem =
            GetGameInstance()->GetSubsystem<UYKSessionSubsystem>();
    }
}

void UYKRoomEntryWidget::SetRoomInfo(
    const FYKRoomInfo& InRoomInfo)
{
    RoomInfo = InRoomInfo;

    if (RoomNameText)
    {
        const FString Name = RoomInfo.RoomName.IsEmpty()
            ? TEXT("이름 없는 방")
            : RoomInfo.RoomName;

        RoomNameText->SetText(FText::FromString(Name));
    }

    if (PlayerCountText)
    {
        const FString PlayerCount = FString::Printf(
            TEXT("%d / %d"),
            RoomInfo.CurrentPlayers,
            RoomInfo.MaxPlayers
        );

        PlayerCountText->SetText(
            FText::FromString(PlayerCount)
        );
    }

    if (RoomStateText)
    {
        const FString State = RoomInfo.bInGame
            ? TEXT("게임 중")
            : TEXT("대기 중");

        RoomStateText->SetText(
            FText::FromString(State)
        );
    }

    if (PingText)
    {
        PingText->SetText(
            FText::FromString(
                FString::Printf(TEXT("%d ms"), RoomInfo.PingMs)
            )
        );
    }

    if (JoinButton)
    {
        JoinButton->SetIsEnabled(
            !RoomInfo.bInGame &&
            RoomInfo.CurrentPlayers < RoomInfo.MaxPlayers
        );
    }
}

void UYKRoomEntryWidget::OnJoinClicked()
{
    if (!SessionSubsystem)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SessionSubsystem을 찾을 수 없습니다."));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("방 참가 시도: %s / SearchIndex: %d"),
        *RoomInfo.RoomName,
        RoomInfo.SearchIndex
    );

    SessionSubsystem->JoinRoom(RoomInfo.SearchIndex);
}