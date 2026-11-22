#include "UI/Steal/YKMatchIntroWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaSource.h"
#include "MediaTexture.h"
#include "TimerManager.h"

namespace
{
    const FName IntroVideoTextureParameter(TEXT("IntroVideo"));
    constexpr float IntroMediaOpenTimeout = 5.0f;
}

void UYKMatchIntroWidget::StartPlayback()
{
    APlayerController* Controller = GetOwningPlayer();
    if (!Controller || !Controller->IsLocalController() || IntroPlayer)
    {
        return;
    }

    WaitingText->SetVisibility(ESlateVisibility::Collapsed);
    if (!IntroSource || !VideoMaterial)
    {
        ShowWaitingForMatch();
        return;
    }

    IntroPlayer = NewObject<UMediaPlayer>(this);
    IntroPlayer->PlayOnOpen = true;
    IntroPlayer->SetLooping(false);
    IntroPlayer->OnMediaOpened.AddDynamic(this, &UYKMatchIntroWidget::HandleMediaOpened);
    IntroPlayer->OnMediaOpenFailed.AddDynamic(this, &UYKMatchIntroWidget::HandleMediaOpenFailed);
    IntroPlayer->OnEndReached.AddDynamic(this, &UYKMatchIntroWidget::ShowWaitingForMatch);

    IntroTexture = NewObject<UMediaTexture>(this);
    IntroTexture->NewStyleOutput = true;
    IntroTexture->AddressX = TA_Clamp;
    IntroTexture->AddressY = TA_Clamp;
    IntroTexture->SetMediaPlayer(IntroPlayer);
    IntroTexture->UpdateResource();

    VideoImage->SetBrushFromMaterial(VideoMaterial);
    VideoImage->GetDynamicMaterial()->SetTextureParameterValue(IntroVideoTextureParameter, IntroTexture);
    VideoImage->SetVisibility(ESlateVisibility::HitTestInvisible);

    IntroSound = NewObject<UMediaSoundComponent>(Controller);
    IntroSound->SetMediaPlayer(IntroPlayer);
    IntroSound->RegisterComponent();

    GetWorld()->GetTimerManager().SetTimer(
        MediaOpenTimer, this, &UYKMatchIntroWidget::HandleOpenTimeout, IntroMediaOpenTimeout, false);
    if (!IntroPlayer->OpenSource(IntroSource))
    {
        UE_LOG(LogTemp, Warning, TEXT("[MatchIntro] Could not open the intro media source."));
        ShowWaitingForMatch();
    }
}

void UYKMatchIntroWidget::HandleMediaOpened(FString /*OpenedUrl*/)
{
    GetWorld()->GetTimerManager().ClearTimer(MediaOpenTimer);
}

void UYKMatchIntroWidget::HandleMediaOpenFailed(FString /*FailedUrl*/)
{
    UE_LOG(LogTemp, Warning, TEXT("[MatchIntro] Failed to load the intro video."));
    ShowWaitingForMatch();
}

void UYKMatchIntroWidget::HandleOpenTimeout()
{
    UE_LOG(LogTemp, Warning, TEXT("[MatchIntro] Timed out while opening the intro video."));
    ShowWaitingForMatch();
}

void UYKMatchIntroWidget::ShowWaitingForMatch()
{
    // 영상이 먼저 끝나면 서버 페이즈가 바뀔 때까지 대기 화면을 유지한다.
    StopPlayback();
    WaitingText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UYKMatchIntroWidget::StopPlayback()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(MediaOpenTimer);
    }
    if (IntroSound)
    {
        IntroSound->SetMediaPlayer(nullptr);
        IntroSound->DestroyComponent();
        IntroSound = nullptr;
    }
    if (IntroPlayer)
    {
        IntroPlayer->OnMediaOpened.RemoveAll(this);
        IntroPlayer->OnMediaOpenFailed.RemoveAll(this);
        IntroPlayer->OnEndReached.RemoveAll(this);
        IntroPlayer->Close();
        IntroTexture->SetMediaPlayer(nullptr);
        IntroPlayer = nullptr;
        IntroTexture = nullptr;
    }
    VideoImage->SetVisibility(ESlateVisibility::Hidden);
    VideoImage->SetBrushFromMaterial(nullptr);
}

void UYKMatchIntroWidget::NativeDestruct()
{
    StopPlayback();
    Super::NativeDestruct();
}
