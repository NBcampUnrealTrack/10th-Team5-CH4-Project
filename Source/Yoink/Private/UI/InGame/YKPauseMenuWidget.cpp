// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/InGame/YKPauseMenuWidget.h"

#include "Components/Button.h"
#include "UI/YKSettingsWidget.h"


UYKPauseMenuWidget::UYKPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    //UserWidget은 기본이 포커스 불가라 키 입력을 못 받음. 이 값은 만들 때만 정할 수 있어서 생성자에서 켬
    SetIsFocusable(true);
}

FReply UYKPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() != EKeys::Escape)
    {
        return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
    }

    //나가기 확인창이 떠 있으면 확인창만 닫음
    if (LeaveConfirmPanel && LeaveConfirmPanel->GetVisibility() == ESlateVisibility::Visible)
    {
        OnConfirmCancelClicked();
        return FReply::Handled();
    }

    //계속하기 버튼과 같은 길로 닫음 (입력 복구는 컨트롤러 ClosePauseMenu가 함)
    OnResumeRequested.Broadcast();
    return FReply::Handled();
}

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
    }

    //누리 서버: 맵 이동 뒤에는 화면에서 내려가 있으니 다시 올림 (일시정지 메뉴와 같은 이유)
    if (!SettingsWidget->IsInViewport())
    {
        SettingsWidget->AddToViewport(200);
    }

    SetVisibility(ESlateVisibility::Collapsed);

    SettingsWidget->SetVisibility(
        ESlateVisibility::Visible
    );

    //포커스를 설정창으로 넘겨야 설정창에서 ESC를 받음
    SettingsWidget->SetFocus();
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