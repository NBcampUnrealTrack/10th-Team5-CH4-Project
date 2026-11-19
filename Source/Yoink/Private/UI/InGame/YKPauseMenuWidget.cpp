// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/InGame/YKPauseMenuWidget.h"

#include "Components/Button.h"
#include "UI/YKSettingsWidget.h"


void UYKPauseMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // 기존 버튼 이벤트
    if (Button_Resume)
    {
        Button_Resume->OnClicked.AddDynamic(
            this,
            &ThisClass::OnResumeClicked
        );
    }

    if (Button_Settings)
    {
        Button_Settings->OnClicked.AddDynamic(
            this,
            &ThisClass::OnSettingsClicked
        );
    }

    if (Button_Leave)
    {
        Button_Leave->OnClicked.AddDynamic(
            this,
            &ThisClass::OnLeaveClicked
        );
    }

    // 나가기 확인창은 처음에 숨김
    if (LeaveConfirmPanel)
    {
        LeaveConfirmPanel->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }

    // 나가기 확인창 취소 버튼
    if (Button_ConfirmCancel)
    {
        Button_ConfirmCancel->OnClicked.AddDynamic(
            this,
            &ThisClass::OnConfirmCancelClicked
        );
    }

    // 나가기 확인창 확정 버튼
    if (Button_ConfirmLeave)
    {
        Button_ConfirmLeave->OnClicked.AddDynamic(
            this,
            &ThisClass::OnConfirmLeaveClicked
        );
    }
}


// 계속하기
void UYKPauseMenuWidget::OnResumeClicked()
{
    OnResumeRequested.Broadcast();
}


// 설정
void UYKPauseMenuWidget::OnSettingsClicked()
{
    if (!SettingsWidgetClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SettingsWidgetClass is missing."));

        return;
    }

    if (!IsValid(SettingsWidget))
    {
        SettingsWidget = CreateWidget<UYKSettingsWidget>(
            GetOwningPlayer(),
            SettingsWidgetClass
        );

        if (!IsValid(SettingsWidget))
        {
            return;
        }

        SettingsWidget->SetParentWidget(this);
        SettingsWidget->AddToViewport(200);
    }

    SetVisibility(ESlateVisibility::Collapsed);

    SettingsWidget->SetVisibility(
        ESlateVisibility::Visible
    );
}


// 게임 나가기
void UYKPauseMenuWidget::OnLeaveClicked()
{ 
    // 바로 나가지 않고 확인창 표시
    if (LeaveConfirmPanel)
    {
        LeaveConfirmPanel->SetVisibility(
            ESlateVisibility::Visible
        );
    }
}

void UYKPauseMenuWidget::OnConfirmCancelClicked()
{
    if (LeaveConfirmPanel)
    {
        LeaveConfirmPanel->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }
}

void UYKPauseMenuWidget::OnConfirmLeaveClicked()
{
    // 확인했을 때만 실제 나가기 요청
    OnLeaveToTitleRequested.Broadcast();
}