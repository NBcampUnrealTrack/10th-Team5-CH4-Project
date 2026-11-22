// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "YKSettingsWidget.generated.h"

class UButton;
class USlider;
class UComboBoxString;
class UTextBlock;

UCLASS()
class YOINK_API UYKSettingsWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:

    UYKSettingsWidget(const FObjectInitializer& ObjectInitializer);

protected:

    virtual void NativeOnInitialized() override;

    //ESC = 닫기 버튼과 같음 (적용 안 한 값은 버림)
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

    // 화면 설정
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> WindowModeComboBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> ResolutionComboBox;


    // 그래픽 품질
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> LowQualityButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> MediumQualityButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> HighQualityButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> EpicQualityButton;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CustomQualityLabel;

    // 조작 설정
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USlider> MouseSensitivitySlider;


    // 사운드 설정
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USlider> MasterVolumeSlider;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USlider> SFXVolumeSlider;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USlider> BGMVolumeSlider;

    //누리 서버: 보이스(상대 목소리) 크기. WBP_Settings에 이 이름의 Slider를 넣으면 바로 동작함 (없어도 컴파일 에러 없음)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<USlider> VoiceVolumeSlider;


    // 보이스 설정
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PushToTalkButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> AlwaysOnButton;


    // 하단 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> DefaultButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CancelButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ApplyButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CloseButton;

    // 버튼 이벤트
    UFUNCTION()
    void OnLowQualityClicked();

    UFUNCTION()
    void OnMediumQualityClicked();

    UFUNCTION()
    void OnHighQualityClicked();

    UFUNCTION()
    void OnEpicQualityClicked();

    UFUNCTION()
    void OnPushToTalkClicked();

    UFUNCTION()
    void OnAlwaysOnClicked();

    UFUNCTION()
    void OnDefaultClicked();

    UFUNCTION()
    void OnCancelClicked();

    UFUNCTION()
    void OnApplyClicked();

    UFUNCTION()
    void OnCloseClicked();


    // 슬라이더 이벤트
    UFUNCTION()
    void OnMouseSensitivityChanged(float Value);

    UFUNCTION()
    void OnMasterVolumeChanged(float Value);

    UFUNCTION()
    void OnSFXVolumeChanged(float Value);

    UFUNCTION()
    void OnBGMVolumeChanged(float Value);

    UFUNCTION()
    void OnVoiceVolumeChanged(float Value);


    // 콤보박스 이벤트
    UFUNCTION()
    void OnWindowModeChanged(
        FString SelectedItem,
        ESelectInfo::Type SelectionType
    );

    UFUNCTION()
    void OnResolutionChanged(
        FString SelectedItem,
        ESelectInfo::Type SelectionType
    );

public:

    // 부모 위젯 설정
    void SetParentWidget(UUserWidget* InParentWidget);

private:
    //누리 서버: 저장된 설정을 콤보박스에 보여 줌. 처음 열 때, 취소, 기본값 때 부름
    void ShowSavedSettings();
    void RefreshSelectedOptions();

    UPROPERTY(Transient)
    TArray<FButtonStyle> OriginalOptionStyles;

protected:

    // 부모 위젯
    UPROPERTY()
    TObjectPtr<UUserWidget> ParentWidget;
};
