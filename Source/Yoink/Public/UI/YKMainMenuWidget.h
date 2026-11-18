// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKMainMenuWidget.generated.h"

class UButton;
class UWidget;
class UFindRoomWidget;
class UYKCreateRoomWidget;

UCLASS()
class YOINK_API UYKMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()
	

protected:

    virtual void NativeOnInitialized() override;

    // 메뉴 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CreateRoomButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> FindRoomButton;

    /*UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> TutorialButton;*/

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> SettingsButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ExitButton;

    // 설정 패널
    //UPROPERTY(meta = (BindWidget))
    //TObjectPtr<UWidget> SettingsPanel;

    //UPROPERTY(meta = (BindWidget))
    //TObjectPtr<UButton> BackButton;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UFindRoomWidget> FindRoomWidgetClass;

    // 버튼 이벤트
    UFUNCTION()
    void OnCreateRoomClicked();

    UFUNCTION()
    void OnFindRoomClicked();

    /*UFUNCTION()
    void OnTutorialClicked();*/

    /*UFUNCTION()
    void OnSettingsClicked();*/

    UFUNCTION()
    void OnExitClicked();

   /* UFUNCTION()
    void OnBackClicked();*/

    // 방 만들기 위젯 클래스
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UYKCreateRoomWidget> CreateRoomWidgetClass;
};
