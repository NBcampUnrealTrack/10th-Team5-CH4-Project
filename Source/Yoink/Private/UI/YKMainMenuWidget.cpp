// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKMainMenuWidget.h"

#include "Components/Button.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Widget.h"
#include "UI/FindRoomWidget.h"
#include "UI/YKCreateRoomWidget.h"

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

    /*if (TutorialButton)
        TutorialButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnTutorialClicked);*/

    /*if (SettingsButton)
        SettingsButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnSettingsClicked);*/

    if (ExitButton)
        ExitButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnExitClicked);

   /* if (BackButton)
        BackButton->OnClicked.AddDynamic(
            this, &UYKMainMenuWidget::OnBackClicked);*/


    // 설정 패널 초기화
   /* if (SettingsPanel)
    {
        SettingsPanel->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }*/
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


// 튜토리얼
//void UYKMainMenuWidget::OnTutorialClicked()
//{
//    UE_LOG(LogTemp, Log, TEXT("Tutorial Map Loading"));
//
//    UGameplayStatics::OpenLevel(
//        this,
//        FName(TEXT("/Game/AYoink/Maps/L_Lobby"))
//    );
//}


// 설정
//void UYKMainMenuWidget::OnSettingsClicked()
//{
//    if (SettingsPanel)
//    {
//        SettingsPanel->SetVisibility(
//            ESlateVisibility::Visible
//        );
//    }
//}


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