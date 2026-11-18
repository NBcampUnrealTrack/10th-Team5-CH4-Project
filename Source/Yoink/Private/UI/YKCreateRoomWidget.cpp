// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKCreateRoomWidget.h"

#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "UI/YKMainMenuWidget.h"

void UYKCreateRoomWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (CreateButton)
    {
        CreateButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKCreateRoomWidget::OnCreateClicked
        );
    }

    if (CancelButton)
    {
        CancelButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKCreateRoomWidget::OnCancelClicked
        );
    }

    if (GetGameInstance())
    {
        SessionSubsystem =
            GetGameInstance()->GetSubsystem<UYKSessionSubsystem>();
    }

    if (!SessionSubsystem)
    {
        if (StatusText)
        {
            StatusText->SetText(
                FText::FromString(TEXT("세션 시스템을 찾을 수 없습니다."))
            );
        }

        return;
    }

    if (PublicButton)
    {
        PublicButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKCreateRoomWidget::OnPublicClicked
        );
    }

    if (PrivateButton)
    {
        PrivateButton->OnClicked.AddUniqueDynamic(
            this,
            &UYKCreateRoomWidget::OnPrivateClicked
        );
    }

    UpdatePrivacyUI();

    // 이벤트 연결
    SessionSubsystem->OnRoomsFound.AddUniqueDynamic(
        this,
        &UYKCreateRoomWidget::HandleRoomsFound
    );

    SessionSubsystem->OnJoinRoomFailed.AddUniqueDynamic(
        this,
        &UYKCreateRoomWidget::HandleJoinRoomFailed
    );
}

void UYKCreateRoomWidget::NativeDestruct()
{
    if (SessionSubsystem)
    {
        SessionSubsystem->OnRoomsFound.RemoveAll(this);
        SessionSubsystem->OnJoinRoomFailed.RemoveAll(this);
    }

    Super::NativeDestruct();
}

void UYKCreateRoomWidget::OnCreateClicked()
{
    if (!SessionSubsystem)
    {
        return;
    }

    if (bIsCreatingRoom)
    {
        return;
    }

    if (!RoomNameInput)
    {
        return;
    }

    const FString RoomName =
        RoomNameInput->GetText().ToString().TrimStartAndEnd();

    if (!ValidateRoomName(RoomName))
    {
        return;
    }

    bIsCreatingRoom = true;

    if (StatusText)
    {
        StatusText->SetText(
            FText::FromString(TEXT("빈 서버 검색 중..."))
        );
    }

    if (CreateButton)
    {
        CreateButton->SetIsEnabled(false);
    }

    // 먼저 서버 목록 검색
    SessionSubsystem->FindRooms();

    FString RoomCode;

    if (bIsPrivateRoom)
    {
        if (!RoomCodeInput)
        {
            return;
        }

        RoomCode = RoomCodeInput->GetText().ToString();

    }
}

void UYKCreateRoomWidget::HandleRoomsFound(
    bool bSuccess,
    const TArray<FYKRoomInfo>& Rooms)
{
    if (!bIsCreatingRoom)
    {
        return;
    }

    if (!bSuccess)
    {
        bIsCreatingRoom = false;

        if (StatusText)
        {
            StatusText->SetText(
                FText::FromString(TEXT("서버 검색에 실패했습니다."))
            );
        }

        if (CreateButton)
        {
            CreateButton->SetIsEnabled(true);
        }

        return;
    }

    // 검색 성공 후 방 생성 요청
    const FString RoomName =
        RoomNameInput->GetText().ToString().TrimStartAndEnd();

    if (StatusText)
    {
        StatusText->SetText(
            FText::FromString(TEXT("빈 서버에 접속하는 중..."))
        );
    }

    SessionSubsystem->CreateRoom(RoomName);
}

void UYKCreateRoomWidget::HandleJoinRoomFailed(
    const FString& Reason)
{
    if (!bIsCreatingRoom)
    {
        return;
    }

    bIsCreatingRoom = false;

    if (StatusText)
    {
        StatusText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("방 생성 실패: %s"),
                    *Reason
                )
            )
        );
    }

    if (CreateButton)
    {
        CreateButton->SetIsEnabled(true);
    }

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("방 생성 실패: %s"),
        *Reason
    );
}

void UYKCreateRoomWidget::OnCancelClicked()
{
    RemoveFromParent();

    if (ParentMenuWidget)
    {
        ParentMenuWidget->SetVisibility(
            ESlateVisibility::Visible
        );
    }
}

bool UYKCreateRoomWidget::ValidateRoomName(
    const FString& RoomName)
{
    if (RoomName.IsEmpty())
    {
        if (StatusText)
        {
            StatusText->SetText(
                FText::FromString(TEXT("방 이름을 입력해 주세요."))
            );
        }

        return false;
    }

    if (RoomName.Len() > 20)
    {
        if (StatusText)
        {
            StatusText->SetText(
                FText::FromString(TEXT("방 이름은 20자까지 가능합니다."))
            );
        }

        return false;
    }

    return true;
}

void UYKCreateRoomWidget::SetParentMenuWidget(
    UYKMainMenuWidget* InParentMenu)
{
    ParentMenuWidget = InParentMenu;
}

void UYKCreateRoomWidget::OnPublicClicked()
{
    bIsPrivateRoom = false;
    UpdatePrivacyUI();
}

void UYKCreateRoomWidget::OnPrivateClicked()
{
    bIsPrivateRoom = true;
    UpdatePrivacyUI();
}

void UYKCreateRoomWidget::UpdatePrivacyUI()
{
    if (RoomCodeInput)
    {
        RoomCodeInput->SetVisibility(
            bIsPrivateRoom
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );
    }
}

