// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKPauseMenuWidget.generated.h"

class UButton;
class UYKSettingsWidget;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYKPauseMenuEvent);

UCLASS()
class YOINK_API UYKPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

    UYKPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

protected:

    virtual void NativeOnInitialized() override;

    //메뉴가 열려 있으면 UIOnly라 ESC가 컨트롤러까지 안 감 → 위젯이 직접 받아서 닫음
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

    // 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Button_Resume;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Button_Settings;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Button_Leave;


    // 설정창
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UYKSettingsWidget> SettingsWidgetClass;

    UPROPERTY()
    TObjectPtr<UYKSettingsWidget> SettingsWidget;


    // 나가기 확인창
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UWidget> LeaveConfirmPanel;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Button_ConfirmCancel;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Button_ConfirmLeave;

    // 버튼 이벤트
    UFUNCTION()
    void OnResumeClicked();

    UFUNCTION()
    void OnSettingsClicked();

    UFUNCTION()
    void OnLeaveClicked();

    // 나가기 확인창 버튼
    UFUNCTION()
    void OnConfirmCancelClicked();

    UFUNCTION()
    void OnConfirmLeaveClicked();
    

public:

    // 게임 복귀 요청
    UPROPERTY(BlueprintAssignable)
    FYKPauseMenuEvent OnResumeRequested;

    // 타이틀 이동 요청
    UPROPERTY(BlueprintAssignable)
    FYKPauseMenuEvent OnLeaveToTitleRequested;
	
};
