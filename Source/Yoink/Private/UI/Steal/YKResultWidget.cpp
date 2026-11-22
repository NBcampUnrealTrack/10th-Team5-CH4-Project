// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/Steal/YKResultWidget.h"

#include "Core/Steal/YKStealGameState.h"
#include "Core/YKPlayerState.h"

#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Characters/YKPlayerController.h"

void UYKResultWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (ReturnToLobbyButton)
    {
        ReturnToLobbyButton->OnClicked.AddDynamic(
            this,
            &UYKResultWidget::HandleReturnToLobbyClicked
        );
    }

    RefreshResultDisplay();
}


void UYKResultWidget::RefreshResultDisplay()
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

    UpdateMatchResult();
    //UpdateMVP();
    UpdatePlayerStatistics();
}


// -------------------------------------------------------
// 경기 결과
// -------------------------------------------------------

void UYKResultWidget::UpdateMatchResult()
{
    AYKStealGameState* GameState =
        GetWorld()->GetGameState<AYKStealGameState>();

    if (!IsValid(GameState))
    {
        return;
    }

    const TArray<int32>& Scores =
        GameState->GetPublicScores();

    if (Scores.IsValidIndex(0) && Team0ScoreText)
    {
        Team0ScoreText->SetText(
            FText::AsNumber(Scores[0])
        );
    }

    if (Scores.IsValidIndex(1) && Team1ScoreText)
    {
        Team1ScoreText->SetText(
            FText::AsNumber(Scores[1])
        );
    }

    // 현재 플레이어의 팀 확인
    AYKPlayerState* LocalPlayerState =
        GetOwningPlayer()
        ? GetOwningPlayer()->GetPlayerState<AYKPlayerState>()
        : nullptr;

    if (LocalPlayerState)
    {
        if (LocalPlayerState->GetTeamId() == EYKTeam::Team0)
        {
            if (Team0NameText)
            {
                Team0NameText->SetText(
                    FText::FromString(TEXT("팀 A · 우리"))
                );
            }

            if (Team1NameText)
            {
                Team1NameText->SetText(
                    FText::FromString(TEXT("팀 B"))
                );
            }
        }
        else if (LocalPlayerState->GetTeamId() == EYKTeam::Team1)
        {
            if (Team0NameText)
            {
                Team0NameText->SetText(
                    FText::FromString(TEXT("팀 A"))
                );
            }

            if (Team1NameText)
            {
                Team1NameText->SetText(
                    FText::FromString(TEXT("팀 B · 우리"))
                );
            }
        }
    }

    // -------------------------------------------------------
    // 승리 팀 배지
    // -------------------------------------------------------

// 기본적으로 두 배지 모두 숨김
    if (ATeamWinnerBadgeText)
    {
        ATeamWinnerBadgeText->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }

    if (BTeamWinnerBadgeText)
    {
        BTeamWinnerBadgeText->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }

    if (ATeamWinnerImage)
    {
        ATeamWinnerImage->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }

    if (BTeamWinnerImage)
    {
        BTeamWinnerImage->SetVisibility(
            ESlateVisibility::Collapsed
        );
    }

    // 경기 결과에 따라 배지 표시
    switch (GameState->GetMatchResult())
    {
    case EYKMatchResult::Team0Win:

        if (ATeamWinnerBadgeText)
        {
            ATeamWinnerBadgeText->SetText(
                FText::FromString(TEXT("승리!"))
            );

            ATeamWinnerBadgeText->SetVisibility(
                ESlateVisibility::Visible
            );
        }

        if (ATeamWinnerImage)
        {
            ATeamWinnerImage->SetVisibility(
                ESlateVisibility::Visible
            );
        }

        break;


    case EYKMatchResult::Team1Win:

        if (BTeamWinnerBadgeText)
        {
            BTeamWinnerBadgeText->SetText(
                FText::FromString(TEXT("승리!"))
            );

            BTeamWinnerBadgeText->SetVisibility(
                ESlateVisibility::Visible
            );
        }

        if (BTeamWinnerImage)
        {
            BTeamWinnerImage->SetVisibility(
                ESlateVisibility::Visible
            );
        }

        break;


    case EYKMatchResult::Draw:

        // 무승부이므로 양쪽 배지 모두 숨김
        break;


    default:

        // 결과 미정도 양쪽 배지 모두 숨김
        break;
    }

    // 마지막 페이즈 표시
    const TArray<FPhaseResult>& PhaseResults =
        GameState->GetPhaseResults();

    if (PhaseResults.Num() > 0 && PhaseEndText)
    {
        const FPhaseResult& LastResult =
            PhaseResults.Last();

        const FString PhaseText = FString::Printf(
            TEXT("%s 종료"),
            *GetPhaseDisplayName(LastResult.Phase)
        );

        PhaseEndText->SetText(
            FText::FromString(PhaseText)
        );
    }
}


// -------------------------------------------------------
// 페이즈 이름
// -------------------------------------------------------

FString UYKResultWidget::GetPhaseDisplayName(EYKPhase Phase) const
{
    switch (Phase)
    {
    case EYKPhase::FirstDay:
        return TEXT("1일차 낮");

    case EYKPhase::FirstNight:
        return TEXT("1일차 밤");

    case EYKPhase::SecondDay:
        return TEXT("2일차 낮");

    case EYKPhase::SecondNight:
        return TEXT("2일차 밤");

    case EYKPhase::ThirdDay:
        return TEXT("3일차 낮");

    case EYKPhase::ThirdNight:
        return TEXT("3일차 밤");

    default:
        return TEXT("경기");
    }
}


// -------------------------------------------------------
// MVP
// -------------------------------------------------------

//void UYKResultWidget::UpdateMVP()
//{
//    AYKStealGameState* GameState =
//        GetWorld()->GetGameState<AYKStealGameState>();
//
//    if (!IsValid(GameState))
//    {
//        return;
//    }
//
//    const TArray<FPlayerStatistics>& Statistics =
//        GameState->GetPlayerStatistics();
//
//    const FPlayerStatistics* MVP = nullptr;
//
//    float HighestScore = -1.0f;
//
//    for (const FPlayerStatistics& Player : Statistics)
//    {
//        const float MVPScore =
//            Player.StolenValue * StolenValueWeight +
//            Player.StatusEffectCount * StatusEffectWeight;
//
//        if (MVPScore > HighestScore)
//        {
//            HighestScore = MVPScore;
//            MVP = &Player;
//        }
//    }
//
//    if (MVP && MVPPlayerNameText)
//    {
//        MVPPlayerNameText->SetText(
//            FText::FromString(MVP->PlayerName)
//        );
//    }
//    else if (MVPPlayerNameText)
//    {
//        MVPPlayerNameText->SetText(
//            FText::FromString(TEXT("MVP 없음"))
//        );
//    }
//}


// -------------------------------------------------------
// 플레이어 통계
// -------------------------------------------------------

void UYKResultWidget::UpdatePlayerStatistics()
{
    AYKStealGameState* GameState =
        GetWorld()->GetGameState<AYKStealGameState>();

    if (!IsValid(GameState) || !PlayerListBox)
    {
        return;
    }

    PlayerListBox->ClearChildren();

    const TArray<FPlayerStatistics>& Statistics =
        GameState->GetPlayerStatistics();

    for (const FPlayerStatistics& Player : Statistics)
    {
        EYKTeam PlayerTeam = EYKTeam::None;

        // PlayerID로 PlayerState 찾기
        for (APlayerState* State : GameState->PlayerArray)
        {
            if (!IsValid(State))
            {
                continue;
            }

            const FString StateID =
                FString::FromInt(State->GetPlayerId());

            if (StateID == Player.PlayerID)
            {
                if (AYKPlayerState* YKState =
                    Cast<AYKPlayerState>(State))
                {
                    PlayerTeam = YKState->GetTeamId();
                }

                break;
            }
        }

        const FString TeamName =
            PlayerTeam == EYKTeam::Team0
            ? TEXT("A")
            : PlayerTeam == EYKTeam::Team1
            ? TEXT("B")
            : TEXT("-");

        // 플레이어 한 줄 생성
        UHorizontalBox* Row =
            NewObject<UHorizontalBox>(this);

        if (!Row)
        {
            continue;
        }

        const FString Values[] =
        {
            Player.PlayerName,
            TeamName,
            FString::FromInt(Player.StolenValue),
            FString::FromInt(Player.StatusEffectCount)
        };

        const float Widths[] =
        {
            1.0f,
            0.7f,
            1.0f,
            1.0f
        };

        for (int32 Index = 0; Index < 4; ++Index)
        {
            UTextBlock* Text =
                NewObject<UTextBlock>(Row);

            if (!Text)
            {
                continue;
            }

            Text->SetText(
                FText::FromString(Values[Index])
            );

            UHorizontalBoxSlot* HboxSlot =
                Row->AddChildToHorizontalBox(Text);

            if (HboxSlot)
            {
                HboxSlot->SetSize(
                    FSlateChildSize(ESlateSizeRule::Fill)
                );

                HboxSlot->SetPadding(
                    FMargin(8.0f, 6.0f)
                );
            }
        }

        PlayerListBox->AddChild(Row);
    }
}


// -------------------------------------------------------
// 로비 복귀 요청
// -------------------------------------------------------

void UYKResultWidget::HandleReturnToLobbyClicked()
{
    AYKPlayerController* PlayerController =
        Cast<AYKPlayerController>(GetOwningPlayer());

    if (!IsValid(PlayerController))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("[Result] PlayerController is invalid.")
        );

        return;
    }

    // 서버에 로비 복귀 요청
    PlayerController->CTS_ReturnToLobby();

    UE_LOG(
        LogTemp,
        Log,
        TEXT("[Result] Requested return to lobby.")
    );
}