// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKMainMenuWidget.h"

#include "Components/Button.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Widget.h"
#include "UI/FindRoomWidget.h"
#include "UI/YKCreateRoomWidget.h"
#include "UI/YKSettingsWidget.h"

void UYKMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // 버튼 이벤트 연결
    if (CreateRoomButton)
        CreateRoomButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnCreateRoomClicked);

    if (FindRoomButton)
        FindRoomButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnFindRoomClicked);

    if (SettingsButton)
    {
        SettingsButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnSettingsClicked);
    }

    if (ExitButton)
        ExitButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnExitClicked);


}

// 방 만들기
void UYKMainMenuWidget::OnCreateRoomClicked()
{

    if (!CreateRoomWidgetClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("CreateRoomWidgetClass가 설정되지 않았습니다."));
        return;
    }

    UYKCreateRoomWidget* CreateRoomWidget =
        CreateWidget<UYKCreateRoomWidget>(
            GetOwningPlayer(),
            CreateRoomWidgetClass
        );

    if (CreateRoomWidget)
    {
        // 부모 메뉴 전달
        CreateRoomWidget->SetParentMenuWidget(this);

        // 메인 메뉴 숨기기
        SetVisibility(ESlateVisibility::Collapsed);

        // 방 만들기 화면 표시
        CreateRoomWidget->AddToViewport();
    }
}


// 방 찾기
void UYKMainMenuWidget::OnFindRoomClicked()
{
    //UE_LOG(LogTemp, Log, TEXT("Find Room Clicked"));

    if (!FindRoomWidgetClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("FindRoomWidgetClass가 설정되지 않았습니다."));
        return;
    }

    UFindRoomWidget* FindRoomWidget =
        CreateWidget<UFindRoomWidget>(
            GetOwningPlayer(),
            FindRoomWidgetClass
        );

    if (FindRoomWidget)
    {
        // 방 목록 화면에 부모 메뉴 전달
        FindRoomWidget->SetParentMenuWidget(this);

        // 메인 메뉴 숨기기
        SetVisibility(ESlateVisibility::Collapsed);

        // 방 목록 화면 표시
        FindRoomWidget->AddToViewport();
    }
}


void UYKMainMenuWidget::OnSettingsClicked()
{
    // 설정 위젯 클래스 확인
    if (!SettingsWidgetClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SettingsWidgetClass가 설정되지 않았습니다."));
        return;
    }

    // 설정 위젯이 없으면 생성
    if (!SettingsWidgetInstance)
    {
        SettingsWidgetInstance = CreateWidget<UYKSettingsWidget>(
            GetOwningPlayer(),
            SettingsWidgetClass
        );

        if (!SettingsWidgetInstance)
        {
            UE_LOG(LogTemp, Error,
                TEXT("SettingsWidget 생성에 실패했습니다."));
            return;
        }

        // 부모 메뉴 전달
        SettingsWidgetInstance->SetParentWidget(this);

        // 최초 생성 시 Viewport 등록
        SettingsWidgetInstance->AddToViewport();
    }

    // 메인 메뉴 숨기기
    SetVisibility(ESlateVisibility::Collapsed);

    // 설정창 다시 표시
    SettingsWidgetInstance->SetVisibility(
        ESlateVisibility::Visible
    );

    //포커스를 설정창으로 넘겨야 설정창에서 ESC를 받음
    SettingsWidgetInstance->SetFocus();
}


// 게임 종료
void UYKMainMenuWidget::OnExitClicked()
{
    UKismetSystemLibrary::QuitGame(
        this,
        GetOwningPlayer(),
        EQuitPreference::Quit,
        false
    );
}


// 설정 화면에서 뒤로 가기
//void UYKMainMenuWidget::OnBackClicked()
//{
//    if (SettingsPanel)
//    {
//        SettingsPanel->SetVisibility(
//            ESlateVisibility::Collapsed
//        );
//    }
//}