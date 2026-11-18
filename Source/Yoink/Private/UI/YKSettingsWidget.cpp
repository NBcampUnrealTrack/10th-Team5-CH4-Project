// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKSettingsWidget.h"

#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/ComboBoxString.h"


void UYKSettingsWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // 그래픽 품질 버튼
    if (LowQualityButton)
        LowQualityButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnLowQualityClicked);

    if (MediumQualityButton)
        MediumQualityButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnMediumQualityClicked);

    if (HighQualityButton)
        HighQualityButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnHighQualityClicked);

    if (EpicQualityButton)
        EpicQualityButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnEpicQualityClicked);


    // 보이스 버튼
    if (PushToTalkButton)
        PushToTalkButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnPushToTalkClicked);

    if (AlwaysOnButton)
        AlwaysOnButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnAlwaysOnClicked);


    // 하단 버튼
    if (DefaultButton)
        DefaultButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnDefaultClicked);

    if (CancelButton)
        CancelButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnCancelClicked);

    if (ApplyButton)
        ApplyButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnApplyClicked);

    if (CloseButton)
        CloseButton->OnClicked.AddDynamic(
            this, &UYKSettingsWidget::OnCloseClicked);


    // 슬라이더
    if (MouseSensitivitySlider)
        MouseSensitivitySlider->OnValueChanged.AddDynamic(
            this, &UYKSettingsWidget::OnMouseSensitivityChanged);

    if (MasterVolumeSlider)
        MasterVolumeSlider->OnValueChanged.AddDynamic(
            this, &UYKSettingsWidget::OnMasterVolumeChanged);

    if (SFXVolumeSlider)
        SFXVolumeSlider->OnValueChanged.AddDynamic(
            this, &UYKSettingsWidget::OnSFXVolumeChanged);

    if (BGMVolumeSlider)
        BGMVolumeSlider->OnValueChanged.AddDynamic(
            this, &UYKSettingsWidget::OnBGMVolumeChanged);


    // 콤보박스
    if (WindowModeComboBox)
        WindowModeComboBox->OnSelectionChanged.AddDynamic(
            this, &UYKSettingsWidget::OnWindowModeChanged);

    if (ResolutionComboBox)
        ResolutionComboBox->OnSelectionChanged.AddDynamic(
            this, &UYKSettingsWidget::OnResolutionChanged);
}


// 그래픽 품질
void UYKSettingsWidget::OnLowQualityClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Low Quality Clicked"));
}

void UYKSettingsWidget::OnMediumQualityClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Medium Quality Clicked"));
}

void UYKSettingsWidget::OnHighQualityClicked()
{
    UE_LOG(LogTemp, Log, TEXT("High Quality Clicked"));
}

void UYKSettingsWidget::OnEpicQualityClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Epic Quality Clicked"));
}


// 보이스
void UYKSettingsWidget::OnPushToTalkClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Push To Talk Clicked"));
}

void UYKSettingsWidget::OnAlwaysOnClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Always On Clicked"));
}


// 하단 버튼
void UYKSettingsWidget::OnDefaultClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Default Clicked"));
}

void UYKSettingsWidget::OnCancelClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Cancel Clicked"));
}

void UYKSettingsWidget::OnApplyClicked()
{
    UE_LOG(LogTemp, Log, TEXT("Apply Clicked"));
}

void UYKSettingsWidget::OnCloseClicked()
{
    // 설정창 숨기기
    SetVisibility(ESlateVisibility::Collapsed);

    // 부모 메뉴 다시 표시
    if (ParentWidget)
    {
        ParentWidget->SetVisibility(
            ESlateVisibility::Visible
        );
    }
}


// 슬라이더
void UYKSettingsWidget::OnMouseSensitivityChanged(float Value)
{
    UE_LOG(LogTemp, Log, TEXT("Mouse Sensitivity: %f"), Value);
}

void UYKSettingsWidget::OnMasterVolumeChanged(float Value)
{
    UE_LOG(LogTemp, Log, TEXT("Master Volume: %f"), Value);
}

void UYKSettingsWidget::OnSFXVolumeChanged(float Value)
{
    UE_LOG(LogTemp, Log, TEXT("SFX Volume: %f"), Value);
}

void UYKSettingsWidget::OnBGMVolumeChanged(float Value)
{
    UE_LOG(LogTemp, Log, TEXT("BGM Volume: %f"), Value);
}


// 콤보박스
void UYKSettingsWidget::OnWindowModeChanged(
    FString SelectedItem,
    ESelectInfo::Type SelectionType)
{
    UE_LOG(LogTemp, Log,
        TEXT("Window Mode: %s"), *SelectedItem);
}

void UYKSettingsWidget::OnResolutionChanged(
    FString SelectedItem,
    ESelectInfo::Type SelectionType)
{
    UE_LOG(LogTemp, Log,
        TEXT("Resolution: %s"), *SelectedItem);
}

void UYKSettingsWidget::SetParentWidget(UUserWidget* InParentWidget)
{
    ParentWidget = InParentWidget;
}
