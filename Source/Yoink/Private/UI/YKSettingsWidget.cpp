// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKSettingsWidget.h"

#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"
#include "Core/YKGameUserSettings.h"

//누리 서버: 창모드 콤보박스 글자. 다른 cpp와 이름이 겹치지 않게 YK 접두사 (Unity Build)
static const TCHAR* YKWindowModeFullscreen = TEXT("전체 화면");
static const TCHAR* YKWindowModeBorderless = TEXT("전체 창 모드");
static const TCHAR* YKWindowModeWindowed = TEXT("창 모드");


UYKSettingsWidget::UYKSettingsWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    //키 입력(ESC)을 받으려면 포커스를 받을 수 있어야 함. 만들 때만 정할 수 있는 값
    SetIsFocusable(true);
}

FReply UYKSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::Escape)
    {
        OnCloseClicked();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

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

    if (VoiceVolumeSlider)
        VoiceVolumeSlider->OnValueChanged.AddDynamic(
            this, &UYKSettingsWidget::OnVoiceVolumeChanged);


    // 콤보박스
    if (WindowModeComboBox)
        WindowModeComboBox->OnSelectionChanged.AddDynamic(
            this, &UYKSettingsWidget::OnWindowModeChanged);

    if (ResolutionComboBox)
        ResolutionComboBox->OnSelectionChanged.AddDynamic(
            this, &UYKSettingsWidget::OnResolutionChanged);

    //누리 서버: 콤보박스 항목은 코드에서 채움. 글자가 곧 값이라 아래 함수들이 이 글자를 읽어 바꿈
    if (WindowModeComboBox)
    {
        WindowModeComboBox->ClearOptions();
        WindowModeComboBox->AddOption(YKWindowModeFullscreen);
        WindowModeComboBox->AddOption(YKWindowModeBorderless);
        WindowModeComboBox->AddOption(YKWindowModeWindowed);
    }

    if (ResolutionComboBox)
    {
        ResolutionComboBox->ClearOptions();
        ResolutionComboBox->AddOption(TEXT("1280 x 720"));
        ResolutionComboBox->AddOption(TEXT("1600 x 900"));
        ResolutionComboBox->AddOption(TEXT("1920 x 1080"));
        ResolutionComboBox->AddOption(TEXT("2560 x 1440"));
    }

    ShowSavedSettings();
}

//누리 서버: 엔진 설정 값과 콤보박스 글자를 서로 바꿈
void UYKSettingsWidget::ShowSavedSettings()
{
    const UGameUserSettings* GameUserSettings = UGameUserSettings::GetGameUserSettings();
    if (GameUserSettings == nullptr) { return; }

    //코드에서 고르는 건 Direct라 아래 변경 함수들이 무시함
    if (WindowModeComboBox)
    {
        const EWindowMode::Type WindowMode = GameUserSettings->GetFullscreenMode();
        WindowModeComboBox->SetSelectedOption(
            WindowMode == EWindowMode::Fullscreen ? YKWindowModeFullscreen
            : WindowMode == EWindowMode::WindowedFullscreen ? YKWindowModeBorderless
            : YKWindowModeWindowed);
    }

    if (ResolutionComboBox)
    {
        const FIntPoint Resolution = GameUserSettings->GetScreenResolution();
        ResolutionComboBox->SetSelectedOption(FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y));
    }

    //누리 서버: 저장된 슬라이더 값 채우기 (SetValue는 OnValueChanged를 부르지 않음)
    if (const UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        if (MouseSensitivitySlider) { MouseSensitivitySlider->SetValue(YKSettings->GetMouseSensitivitySlider()); }
        if (MasterVolumeSlider) { MasterVolumeSlider->SetValue(YKSettings->GetMasterVolumeSlider()); }
        if (SFXVolumeSlider) { SFXVolumeSlider->SetValue(YKSettings->GetSFXVolumeSlider()); }
        if (BGMVolumeSlider) { BGMVolumeSlider->SetValue(YKSettings->GetMusicVolumeSlider()); }
        if (VoiceVolumeSlider) { VoiceVolumeSlider->SetValue(YKSettings->GetVoiceVolumeSlider()); }
        YKSettings->ApplyVolumes(this);
    }
    RefreshSelectedOptions();
}

void UYKSettingsWidget::RefreshSelectedOptions()
{
    const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
    if (!Settings) { return; }

    UButton* Buttons[] = {LowQualityButton, MediumQualityButton, HighQualityButton, EpicQualityButton,
                         PushToTalkButton, AlwaysOnButton};
    if (OriginalOptionStyles.IsEmpty())
    {
        for (const UButton* Button : Buttons)
        {
            OriginalOptionStyles.Add(Button ? Button->GetStyle() : FButtonStyle());
        }
    }

    const int32 Quality = Settings->GetOverallScalabilityLevel();
    if (CustomQualityLabel)
    {
        CustomQualityLabel->SetVisibility(Quality >= 0 && Quality < 4
            ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    const UYKGameUserSettings* YKSettings = Cast<UYKGameUserSettings>(Settings);
    const int32 SelectedVoice = YKSettings ? (YKSettings->IsAlwaysOnVoice() ? 5 : 4) : INDEX_NONE;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Buttons); ++Index)
    {
        if (!Buttons[Index]) { continue; }
        FButtonStyle Style = OriginalOptionStyles[Index];
        const bool bSelected = Index < 4 ? Index == Quality : Index == SelectedVoice;
        if (bSelected)
        {
            // 디자이너에서 지정한 Pressed 이미지를 선택된 동안 유지한다.
            Style.Normal = Style.Pressed;
            Style.Hovered = Style.Pressed;
        }
        Buttons[Index]->SetStyle(Style);
    }
}

// 그래픽 품질
//누리 서버: Set은 값만 바꾸고 적용 버튼(ApplySettings) 때 화면에 반영됨. 0 낮음 ~ 3 최고
void UYKSettingsWidget::OnLowQualityClicked()
{
    UGameUserSettings::GetGameUserSettings()->SetOverallScalabilityLevel(0);
    RefreshSelectedOptions();
}

void UYKSettingsWidget::OnMediumQualityClicked()
{
    UGameUserSettings::GetGameUserSettings()->SetOverallScalabilityLevel(1);
    RefreshSelectedOptions();
}

void UYKSettingsWidget::OnHighQualityClicked()
{
    UGameUserSettings::GetGameUserSettings()->SetOverallScalabilityLevel(2);
    RefreshSelectedOptions();
}

void UYKSettingsWidget::OnEpicQualityClicked()
{
    UGameUserSettings::GetGameUserSettings()->SetOverallScalabilityLevel(3);
    RefreshSelectedOptions();
}


// 보이스
//누리 서버: 값만 바꿔 두고 적용 때 저장됨. 경기에 들어가면 YKPlayerController가 읽어서 켬
void UYKSettingsWidget::OnPushToTalkClicked()
{
    if (UYKGameUserSettings* GameUserSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        GameUserSettings->ChangeAlwaysOnVoice(false);
        RefreshSelectedOptions();
    }
}

void UYKSettingsWidget::OnAlwaysOnClicked()
{
    if (UYKGameUserSettings* GameUserSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        GameUserSettings->ChangeAlwaysOnVoice(true);
        RefreshSelectedOptions();
    }
}


// 하단 버튼
//누리 서버: 기본값으로 바꿔만 둠. 적용을 눌러야 반영되고 저장됨
void UYKSettingsWidget::OnDefaultClicked()
{
    UGameUserSettings::GetGameUserSettings()->SetToDefaults();
    ShowSavedSettings();
}

//누리 서버: 바꿔 둔 값을 버리고 ini에 저장된 값으로 되돌림
void UYKSettingsWidget::OnCancelClicked()
{
    UGameUserSettings::GetGameUserSettings()->LoadSettings(true);
    ShowSavedSettings();
}

//누리 서버: 화면에 반영하고 저장함 (ApplySettings 안에서 SaveSettings까지 부름, GameUserSettings.cpp 532)
void UYKSettingsWidget::OnApplyClicked()
{
    UGameUserSettings::GetGameUserSettings()->ApplySettings(false);
    RefreshSelectedOptions();
    UE_LOG(LogTemp, Log, TEXT("[Settings] 설정을 적용하고 저장했습니다."));
}

void UYKSettingsWidget::OnCloseClicked()
{
    //누리 서버: 적용 안 하고 닫으면 바꿔 둔 값은 버림. 위젯은 지우지 않고 숨겼다가 다시 보여 주므로
    //슬라이더도 저장된 값으로 다시 채워야 함 (안 하면 다음에 열 때 0인데 소리는 1배인 상태가 됨). 볼륨 되돌리기도 그 안에서 함
    UGameUserSettings::GetGameUserSettings()->LoadSettings(true);
    ShowSavedSettings();

    // 설정창 숨기기
    SetVisibility(ESlateVisibility::Collapsed);

    // 부모 메뉴 다시 표시
    if (ParentWidget)
    {
        ParentWidget->SetVisibility(
            ESlateVisibility::Visible
        );

        //닫힌 설정창 버튼에 남은 포커스를 부모로 돌려줌 → 일시정지 메뉴에서 ESC가 다시 먹음
        ParentWidget->SetFocus();
    }
}


// 슬라이더
//누리 서버: 값만 바꾸고 바로 느낄 수 있게 반영(미리 듣기). 저장은 적용 버튼, 취소/닫기는 ini 값으로 되돌림
void UYKSettingsWidget::OnMouseSensitivityChanged(float Value)
{
    //감도는 Look이 매 프레임 이 값을 읽어서 따로 적용할 게 없음
    if (UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ChangeMouseSensitivitySlider(Value);
    }
}

void UYKSettingsWidget::OnMasterVolumeChanged(float Value)
{
    if (UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ChangeMasterVolumeSlider(Value);
        YKSettings->ApplyVolumes(this);
    }
}

void UYKSettingsWidget::OnSFXVolumeChanged(float Value)
{
    if (UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ChangeSFXVolumeSlider(Value);
        YKSettings->ApplyVolumes(this);
    }
}

void UYKSettingsWidget::OnBGMVolumeChanged(float Value)
{
    if (UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ChangeMusicVolumeSlider(Value);
        YKSettings->ApplyVolumes(this);
    }
}

void UYKSettingsWidget::OnVoiceVolumeChanged(float Value)
{
    if (UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ChangeVoiceVolumeSlider(Value);
        YKSettings->ApplyVolumes(this);
    }
}


// 콤보박스
void UYKSettingsWidget::OnWindowModeChanged(
    FString SelectedItem,
    ESelectInfo::Type SelectionType)
{
    //누리 서버: 코드에서 고른 것(ShowSavedSettings)은 무시하고 플레이어가 고른 것만 바꿔 둠
    if (SelectionType == ESelectInfo::Direct) { return; }

    const EWindowMode::Type WindowMode =
        SelectedItem == YKWindowModeFullscreen ? EWindowMode::Fullscreen
        : SelectedItem == YKWindowModeBorderless ? EWindowMode::WindowedFullscreen
        : EWindowMode::Windowed;
    UGameUserSettings::GetGameUserSettings()->SetFullscreenMode(WindowMode);
}

void UYKSettingsWidget::OnResolutionChanged(
    FString SelectedItem,
    ESelectInfo::Type SelectionType)
{
    if (SelectionType == ESelectInfo::Direct) { return; }

    //"1920 x 1080" → 1920, 1080
    FString Width;
    FString Height;
    if (!SelectedItem.Split(TEXT(" x "), &Width, &Height)) { return; }

    UGameUserSettings::GetGameUserSettings()->SetScreenResolution(FIntPoint(FCString::Atoi(*Width), FCString::Atoi(*Height)));
}

void UYKSettingsWidget::SetParentWidget(UUserWidget* InParentWidget)
{
    ParentWidget = InParentWidget;
}
