// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKLobbyWidget.h"

#include "Core/YKPlayerState.h"

#include "GameFramework/GameStateBase.h"
#include "Components/VerticalBox.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/World.h"
#include "Characters/YKPlayerController.h"
#include "Components/Button.h"

void UYKLobbyWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 0.5초마다 플레이어 목록 갱신
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            RefreshTimerHandle,
            this,
            &UYKLobbyWidget::RefreshPlayerList,
            0.5f,
            true
        );
    }

    // 최초 생성 시 즉시 갱신
    RefreshPlayerList();

    if (IsValid(ReadyButton))
    {
        ReadyButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnReadyButtonClicked
        );
    }

    if (IsValid(StartMatchButton))
    {
        StartMatchButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnStartMatchButtonClicked
        );
    }
}

void UYKLobbyWidget::NativeDestruct()
{
    // 위젯이 제거되면 타이머 정리
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(
            RefreshTimerHandle
        );
    }

    if (IsValid(ReadyButton))
    {
        ReadyButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnReadyButtonClicked
        );
    }

    if (IsValid(StartMatchButton))
    {
        StartMatchButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnStartMatchButtonClicked
        );
    }

    Super::NativeDestruct();
}

void UYKLobbyWidget::RefreshPlayerList()
{
    // 로컬 플레이어가 방장인지 확인
    AYKPlayerController* PC =
        Cast<AYKPlayerController>(GetOwningPlayer());

    AYKPlayerState* LocalPlayerState =
        PC ? PC->GetPlayerState<AYKPlayerState>() : nullptr;

    // 로컬 플레이어의 방장 여부 확인
    const bool bIsLeader =
        IsValid(LocalPlayerState) && LocalPlayerState->IsLeader();

    // 방장만 게임 시작 가능
    if (IsValid(StartMatchButton))
    {
        StartMatchButton->SetIsEnabled(
            IsValid(LocalPlayerState) && bIsLeader
        );
    }

    // 일반 플레이어만 준비 가능
    if (IsValid(ReadyButton))
    {
        ReadyButton->SetIsEnabled(
            IsValid(LocalPlayerState) && !bIsLeader
        );
    }

    // 준비 버튼 상태 갱신
    if (IsValid(ReadyButton) && IsValid(ReadyButtonText))
    {
        if (!IsValid(LocalPlayerState))
        {
            ReadyButton->SetIsEnabled(false);
            ReadyButtonText->SetText(FText::FromString(TEXT("Ready")));
        }
        else if (LocalPlayerState->IsLeader())
        {
            ReadyButton->SetIsEnabled(false);
            ReadyButtonText->SetText(FText::FromString(TEXT("Ready(Host)")));
        }
        else
        {
            ReadyButton->SetIsEnabled(true);

            if (LocalPlayerState->IsReady())
            {
                ReadyButtonText->SetText(FText::FromString(TEXT("ReadyCancel")));
            }
            else
            {
                ReadyButtonText->SetText(FText::FromString(TEXT("Ready")));
            }
        }
    }

    // 위젯 참조 확인
    if (!IsValid(Team0PlayerList) ||
        !IsValid(Team1PlayerList) ||
        !IsValid(LobbyStatusText) ||
        !IsValid(Team0CountText) ||
        !IsValid(Team1CountText))
    {
        return;
    }

    // 현재 GameState 가져오기
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    AGameStateBase* CurrentGameState = World->GetGameState();

    if (!IsValid(CurrentGameState))
    {
        return;
    }

    // 기존 목록 초기화
    Team0PlayerList->ClearChildren();
    Team1PlayerList->ClearChildren();

    int32 Team0Count = 0;
    int32 Team1Count = 0;

    // 접속한 모든 플레이어 확인
    for (APlayerState* PlayerState : CurrentGameState->PlayerArray)
    {
        AYKPlayerState* YKPlayerState =
            Cast<AYKPlayerState>(PlayerState);

        if (!IsValid(YKPlayerState))
        {
            continue;
        }

        // 팀 정보 가져오기
        const EYKTeam TeamId = YKPlayerState->GetTeamId();

        // 팀이 배정되지 않은 플레이어는 제외
        if (TeamId == EYKTeam::None)
        {
            continue;
        }

        // 플레이어 이름
        FString PlayerName = YKPlayerState->GetPlayerName();

        // 방장 표시
        if (YKPlayerState->IsLeader())
        {
            PlayerName += TEXT(" ★");
        }

        // 준비 상태
        FString ReadyText;

        if (YKPlayerState->IsLeader())
        {
            ReadyText = TEXT("방장");
        }
        else if (YKPlayerState->IsReady())
        {
            ReadyText = TEXT("준비 완료");
        }
        else
        {
            ReadyText = TEXT("대기 중");
        }

        // 최종 표시 문자열
        const FString DisplayText = FString::Printf(
            TEXT("%s | %s"),
            *PlayerName,
            *ReadyText
        );

        // 플레이어 이름을 표시할 TextBlock 생성
        UTextBlock* PlayerText =
            WidgetTree->ConstructWidget<UTextBlock>(
                UTextBlock::StaticClass()
            );

        if (!IsValid(PlayerText))
        {
            continue;
        }

        PlayerText->SetText(
            FText::FromString(DisplayText)
        );

        // 팀에 따라 목록 추가
        switch (TeamId)
        {
        case EYKTeam::Team0:

            Team0PlayerList->AddChildToVerticalBox(PlayerText);
            ++Team0Count;

            break;

        case EYKTeam::Team1:

            Team1PlayerList->AddChildToVerticalBox(PlayerText);
            ++Team1Count;

            break;

        default:
            break;
        }
    }

    const int32 TotalPlayerCount = Team0Count + Team1Count;

    // 전체 인원
    LobbyStatusText->SetText(
        FText::FromString(
            FString::Printf(
                TEXT("현재 인원: %d/6"),
                TotalPlayerCount
            )
        )
    );

    // 팀별 인원
    Team0CountText->SetText(
        FText::FromString(
            FString::Printf(TEXT("%d/3"), Team0Count)
        )
    );

    Team1CountText->SetText(
        FText::FromString(
            FString::Printf(TEXT("%d/3"), Team1Count)
        )
    );
}

void UYKLobbyWidget::OnReadyButtonClicked()
{
    AYKPlayerController* PC =
        Cast<AYKPlayerController>(GetOwningPlayer());

    if (!IsValid(PC)) return;

    AYKPlayerState* PS =
        PC->GetPlayerState<AYKPlayerState>();

    if (!IsValid(PS)) return;

    // 방장은 준비 버튼을 사용할 수 없음
    if (PS->IsLeader()) return;

    PC->CTS_ChangeReady(!PS->IsReady());
}

void UYKLobbyWidget::OnStartMatchButtonClicked()
{
    AYKPlayerController* PC =
        Cast<AYKPlayerController>(GetOwningPlayer());

    if (!IsValid(PC)) return;

    AYKPlayerState* PS =
        PC->GetPlayerState<AYKPlayerState>();

    if (!IsValid(PS)) return;

    // 방장만 시작 가능
    if (!PS->IsLeader()) return;

    PC->CTS_StartMatch();
}