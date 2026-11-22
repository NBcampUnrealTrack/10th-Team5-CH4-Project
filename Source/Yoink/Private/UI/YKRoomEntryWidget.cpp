// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKRoomEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/FindRoomWidget.h"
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

    // 참가 버튼 활성화 여부
    if (JoinButton)
    {
        JoinButton->SetIsEnabled(
            !RoomInfo.bInGame &&
            RoomInfo.CurrentPlayers < RoomInfo.MaxPlayers
        );
    }
}

// 부모 FindRoomWidget 설정
void UYKRoomEntryWidget::SetParentFindRoomWidget(
    UFindRoomWidget* InParentWidget)
{
    ParentFindRoomWidget = InParentWidget;
}


void UYKRoomEntryWidget::OnJoinClicked()
{
    if (!ParentFindRoomWidget)
    {
        UE_LOG(LogTemp, Error,
            TEXT("부모 FindRoomWidget을 찾을 수 없습니다."));
        return;
    }

    ParentFindRoomWidget->HandleRoomEntryJoinRequested(
        RoomInfo.SearchIndex,
        RoomInfo.RoomName
    );
}