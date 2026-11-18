// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKMainMenuWidget.generated.h"

class UButton;
class UWidget;
class UFindRoomWidget;
class UYKCreateRoomWidget;
class UYKSettingsWidget;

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

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> SettingsButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ExitButton;


    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UFindRoomWidget> FindRoomWidgetClass;

    // 버튼 이벤트
    UFUNCTION()
    void OnCreateRoomClicked();

    UFUNCTION()
    void OnFindRoomClicked();

    UFUNCTION()
    void OnExitClicked();


    // 방 만들기 위젯 클래스
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UYKCreateRoomWidget> CreateRoomWidgetClass;

    // 설정 위젯 클래스
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UYKSettingsWidget> SettingsWidgetClass;

    // 생성된 설정 위젯
    UPROPERTY()
    TObjectPtr<UYKSettingsWidget> SettingsWidgetInstance;

    // 설정 버튼 이벤트
    UFUNCTION()
    void OnSettingsClicked();
};
