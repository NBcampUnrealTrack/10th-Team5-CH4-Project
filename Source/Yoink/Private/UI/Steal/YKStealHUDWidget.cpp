// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Steal/YKStealHUDWidget.h"

#include "Core/Steal/YKStealGameState.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

void UYKStealHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    BindGameState();

    // 0.1초마다 HUD 갱신
    GetWorld()->GetTimerManager().SetTimer(
        HUDUpdateTimer,
        this,
        &UYKStealHUDWidget::UpdateHUD,
        0.1f,
        true
    );

    UpdateHUD();
}

void UYKStealHUDWidget::NativeDestruct()
{
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(HUDUpdateTimer);
    }

    if (AYKStealGameState* GameState = BoundGameState.Get())
    {
        GameState->OnPublicScoresChanged.RemoveDynamic(
            this,
            &UYKStealHUDWidget::HandlePublicScoresChanged
        );

        GameState->OnPhaseChanged.RemoveDynamic(
            this,
            &UYKStealHUDWidget::HandlePhaseChanged
        );
    }

    BoundGameState.Reset();

    Super::NativeDestruct();
}

void UYKStealHUDWidget::BindGameState()
{
    AYKStealGameState* GameState =
        GetWorld()->GetGameState<AYKStealGameState>();

    if (!IsValid(GameState))
    {
        return;
    }

    if (BoundGameState.Get() == GameState)
    {
        return;
    }

    // 기존 연결 해제
    if (AYKStealGameState* PreviousGameState = BoundGameState.Get())
    {
        PreviousGameState->OnPublicScoresChanged.RemoveDynamic(
            this,
            &UYKStealHUDWidget::HandlePublicScoresChanged
        );

        PreviousGameState->OnPhaseChanged.RemoveDynamic(
            this,
            &UYKStealHUDWidget::HandlePhaseChanged
        );
    }

    BoundGameState = GameState;

    // 점수 변경 이벤트 연결
    GameState->OnPublicScoresChanged.AddUniqueDynamic(
        this,
        &UYKStealHUDWidget::HandlePublicScoresChanged
    );

    // 페이즈 변경 이벤트 연결
    GameState->OnPhaseChanged.AddUniqueDynamic(
        this,
        &UYKStealHUDWidget::HandlePhaseChanged
    );
}

void UYKStealHUDWidget::HandlePublicScoresChanged()
{
    UpdateHUD();
}

void UYKStealHUDWidget::HandlePhaseChanged()
{
    UpdateHUD();
}

void UYKStealHUDWidget::UpdateHUD()
{
    if (!GetWorld())
    {
        return;
    }

    // GameState 연결이 아직 안 됐다면 재시도
    if (!BoundGameState.IsValid())
    {
        BindGameState();
    }

    AYKStealGameState* GameState = BoundGameState.Get();

    if (!IsValid(GameState))
    {
        return;
    }

    // 팀 점수 갱신
    const TArray<int32>& Scores = GameState->GetPublicScores();

    if (Team0ScoreText && Scores.IsValidIndex(0))
    {
        Team0ScoreText->SetText(
            FText::AsNumber(Scores[0])
        );
    }

    if (Team1ScoreText && Scores.IsValidIndex(1))
    {
        Team1ScoreText->SetText(
            FText::AsNumber(Scores[1])
        );
    }

    // 현재 페이즈 갱신
    if (PhaseText)
    {
        const UEnum* PhaseEnum = StaticEnum<EYKPhase>();

        if (PhaseEnum)
        {
            PhaseText->SetText(
                PhaseEnum->GetDisplayNameTextByValue(
                    static_cast<int64>(GameState->GetCurrentPhase())
                )
            );
        }
    }

    UpdateRemainingTime();
}

void UYKStealHUDWidget::UpdateRemainingTime()
{
    AYKStealGameState* GameState = BoundGameState.Get();

    if (!IsValid(GameState) || !RemainingTimeText)
    {
        return;
    }

    const float RemainingSeconds =
        GameState->GetRemainingPhaseTime();

    // 올림 처리하여 남은 시간이 1초 미만일 때도 00:01로 표시
    const int32 TotalSeconds =
        FMath::Max(0, FMath::CeilToInt(RemainingSeconds));

    const int32 Minutes = TotalSeconds / 60;
    const int32 Seconds = TotalSeconds % 60;

    const FString TimeString = FString::Printf(
        TEXT("%02d:%02d"),
        Minutes,
        Seconds
    );

    RemainingTimeText->SetText(
        FText::FromString(TimeString)
    );
}