// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Steal/YKDayPhaseWidget.h"

#include "Core/Steal/YKStealGameState.h"

#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"

#include "Engine/World.h"
#include "TimerManager.h"

#include "UI/Steal/YKStrategyEntryWidget.h"

#include "Components/VerticalBox.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"

void UYKDayPhaseWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // GameState 연결
    BindGameState();

    // 0.1초마다 UI 갱신
    GetWorld()->GetTimerManager().SetTimer(
        UIUpdateTimer,
        this,
        &UYKDayPhaseWidget::UpdateDayPhaseUI,
        0.1f,
        true
    );

    UpdateDayPhaseUI();
}


void UYKDayPhaseWidget::NativeDestruct()
{
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(UIUpdateTimer);
    }

    if (AYKStealGameState* GameState = BoundGameState.Get())
    {
        GameState->OnPublicScoresChanged.RemoveDynamic(
            this,
            &UYKDayPhaseWidget::HandlePublicScoresChanged
        );

        GameState->OnPhaseChanged.RemoveDynamic(
            this,
            &UYKDayPhaseWidget::HandlePhaseChanged
        );
    }

    BoundGameState.Reset();

    Super::NativeDestruct();
}


// GameState 연결
void UYKDayPhaseWidget::BindGameState()
{
    if (!GetWorld())
    {
        return;
    }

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

    BoundGameState = GameState;

    // 점수 변경 이벤트 연결
    GameState->OnPublicScoresChanged.AddUniqueDynamic(
        this,
        &UYKDayPhaseWidget::HandlePublicScoresChanged
    );

    // 페이즈 변경 이벤트 연결
    GameState->OnPhaseChanged.AddUniqueDynamic(
        this,
        &UYKDayPhaseWidget::HandlePhaseChanged
    );
}


// 점수 변경 시
void UYKDayPhaseWidget::HandlePublicScoresChanged()
{
    UpdateDayPhaseUI();
}


// 페이즈 변경 시
void UYKDayPhaseWidget::HandlePhaseChanged()
{
    UpdateDayPhaseUI();
}


// 전체 UI 갱신
void UYKDayPhaseWidget::UpdateDayPhaseUI()
{
    if (!GetWorld())
    {
        return;
    }

    // GameState 연결 재시도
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

    // 남은 시간 갱신
    UpdateRemainingTime();

    // 플레이어 목록 갱신
    UpdatePlayerList();
}


// 남은 시간 및 Progress Bar 갱신
void UYKDayPhaseWidget::UpdateRemainingTime()
{
    AYKStealGameState* GameState = BoundGameState.Get();

    if (!IsValid(GameState))
    {
        return;
    }

    // 남은 시간
    const float RemainingSeconds =
        GameState->GetRemainingPhaseTime();

    // 올림 처리
    const int32 TotalSeconds =
        FMath::Max(0, FMath::CeilToInt(RemainingSeconds));

    const int32 Minutes = TotalSeconds / 60;
    const int32 Seconds = TotalSeconds % 60;

    // MM:SS 변환
    const FString TimeString = FString::Printf(
        TEXT("%02d:%02d"),
        Minutes,
        Seconds
    );

    if (RemainingTimeText)
    {
        RemainingTimeText->SetText(
            FText::FromString(TimeString)
        );
    }

    // Progress Bar 갱신
    if (PhaseProgressBar)
    {
        const float TotalDuration =
            GameState->GetPhaseDuration();

        float Progress = 0.0f;

        if (TotalDuration > 0.0f)
        {
            Progress = RemainingSeconds / TotalDuration;
        }

        PhaseProgressBar->SetPercent(
            FMath::Clamp(Progress, 0.0f, 1.0f)
        );
    }
}

void UYKDayPhaseWidget::UpdatePlayerList()
{

    AYKStealGameState* GameState = BoundGameState.Get();

    if (!IsValid(GameState) ||
        !IsValid(PlayerStrategyList) ||
        !StrategyEntryWidgetClass ||
        !GetOwningPlayer())
    {
        return;
    }

    // 내 PlayerState 가져오기
    AYKPlayerState* MyPlayerState =
        GetOwningPlayer()->GetPlayerState<AYKPlayerState>();

    if (!IsValid(MyPlayerState))
    {
        return;
    }

    // 내 팀 ID
    const EYKTeam MyTeamId = MyPlayerState->GetTeamId();

    // 내 팀 플레이어만 수집
    TArray<AYKPlayerState*> Teammates;

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        AYKPlayerState* OtherPlayerState =
            Cast<AYKPlayerState>(PlayerState);

        if (!IsValid(OtherPlayerState))
        {
            continue;
        }

        if (OtherPlayerState->GetTeamId() != MyTeamId)
        {
            continue;
        }

        Teammates.Add(OtherPlayerState);
    }

    // 현재 표시 목록과 비교
    bool bPlayerListChanged =
        DisplayedPlayerStates.Num() != Teammates.Num();

    if (!bPlayerListChanged)
    {
        for (int32 i = 0; i < Teammates.Num(); ++i)
        {
            if (DisplayedPlayerStates[i].Get() != Teammates[i])
            {
                bPlayerListChanged = true;
                break;
            }
        }
    }

    // 팀원 목록이 변경된 경우 Entry 재생성
    if (bPlayerListChanged)
    {
        PlayerStrategyList->ClearChildren();
        DisplayedPlayerStates.Empty();

        for (AYKPlayerState* Teammate : Teammates)
        {
            UYKStrategyEntryWidget* Entry =
                CreateWidget<UYKStrategyEntryWidget>(
                    GetOwningPlayer(),
                    StrategyEntryWidgetClass
                );

            if (!IsValid(Entry))
            {
                continue;
            }

            Entry->SetPlayerInfo(Teammate);

            PlayerStrategyList->AddChild(Entry);
            DisplayedPlayerStates.Add(Teammate);
        }
    }

    // 팀원들의 작전 선택 표시 갱신
    for (int32 i = 0; i < Teammates.Num(); ++i)
    {
        AYKPlayerState* Teammate = Teammates[i];

        UYKStrategyEntryWidget* Entry =
            Cast<UYKStrategyEntryWidget>(
                PlayerStrategyList->GetChildAt(i)
            );

        if (!IsValid(Entry))
        {
            continue;
        }

        FText StrategyText;

        switch (Teammate->GetStrategy())
        {
        case EYKStrategy::Defense:
            StrategyText = FText::FromString(TEXT("Defense"));
            break;

        case EYKStrategy::Attack:
            StrategyText = FText::FromString(TEXT("Attack"));
            break;

        case EYKStrategy::Farming:
            StrategyText = FText::FromString(TEXT("Farming"));
            break;

        default:
            StrategyText = FText::FromString(TEXT("None"));
            break;
        }

        Entry->SetStrategyText(StrategyText);
    }
}