// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKCreateRoomWidget.h"

#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "UI/YKMainMenuWidget.h"

void UYKCreateRoomWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 버튼 이벤트 연결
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

    // 세션 서브시스템 가져오기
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

    // 방 생성 실패 이벤트 연결
    SessionSubsystem->OnJoinRoomFailed.AddUniqueDynamic(
        this,
        &UYKCreateRoomWidget::HandleJoinRoomFailed
    );

    // 상태 텍스트 숨김
    if (StatusText)
    {
        StatusText->SetVisibility(ESlateVisibility::Collapsed);
    }

    // 기본 공개 설정 UI 적용
    UpdatePrivacyUI();
}

void UYKCreateRoomWidget::NativeDestruct()
{
    if (SessionSubsystem)
    {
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

    // 방 이름 가져오기
    const FString RoomName =
        RoomNameInput->GetText().ToString().TrimStartAndEnd();

    // 방 이름 검증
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

    // 중복 생성 방지
    if (CreateButton)
    {
        CreateButton->SetIsEnabled(false);
    }

    // 방 생성 요청
    // 공개 여부를 함께 전달
    SessionSubsystem->CreateRoom(
        RoomName,
        bIsPrivateRoom
    );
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
    // 선택된 버튼은 어둡게
    // 선택되지 않은 버튼은 회색으로 표시

    if (PublicButton)
    {
        PublicButton->SetBackgroundColor(
            bIsPrivateRoom
            ? FLinearColor(0.35f, 0.35f, 0.35f, 1.f)
            : FLinearColor(0.08f, 0.08f, 0.08f, 1.f)
        );
    }

    if (PrivateButton)
    {
        PrivateButton->SetBackgroundColor(
            bIsPrivateRoom
            ? FLinearColor(0.08f, 0.08f, 0.08f, 1.f)
            : FLinearColor(0.35f, 0.35f, 0.35f, 1.f)
        );
    }
}
