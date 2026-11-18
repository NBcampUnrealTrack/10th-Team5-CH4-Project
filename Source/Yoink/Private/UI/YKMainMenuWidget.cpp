// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKMainMenuWidget.h"

#include "Components/Button.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Widget.h"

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
    UE_LOG(LogTemp, Log, TEXT("Create Room Clicked"));
}


// 방 찾기
void UYKMainMenuWidget::OnFindRoomClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Find Room Clicked"));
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