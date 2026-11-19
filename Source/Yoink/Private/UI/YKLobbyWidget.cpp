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
#include "Components/CanvasPanel.h"
#include "Core/YKSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Core/YKLobbyGameState.h"
#include "HAL/PlatformApplicationMisc.h"

void UYKLobbyWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 기본 화면은 펼침 상태
    SetLobbyCollapsed(false);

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

    // 접기 버튼 연결
    if (IsValid(CollapseButton))
    {
        CollapseButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnCollapseButtonClicked
        );
    }

    // 펼치기 버튼 연결
    if (IsValid(ExpandButton))
    {
        ExpandButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnExpandButtonClicked
        );
    }

    // 방 나가기 버튼 연결
    if (IsValid(LeaveRoomButton))
    {
        LeaveRoomButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnLeaveRoomButtonClicked
        );
    }

    // 방 코드 복사 버튼 연결
    if (IsValid(CopyButton))
    {
        CopyButton->OnClicked.AddDynamic(
            this,
            &UYKLobbyWidget::OnCopyRoomCodeClicked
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

    if (IsValid(CollapseButton))
    {
        CollapseButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnCollapseButtonClicked
        );
    }

    if (IsValid(ExpandButton))
    {
        ExpandButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnExpandButtonClicked
        );
    }

    if (IsValid(LeaveRoomButton))
    {
        LeaveRoomButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnLeaveRoomButtonClicked
        );
    }

    if (IsValid(CopyButton))
    {
        CopyButton->OnClicked.RemoveDynamic(
            this,
            &UYKLobbyWidget::OnCopyRoomCodeClicked
        );
    }

    Super::NativeDestruct();
}

void UYKLobbyWidget::RefreshPlayerList()
{
    // 방 정보 갱신
    RefreshRoomInfo();

    // 게임 시작 조건 갱신
    RefreshStartCondition();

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
        StartMatchButton->SetVisibility(
            bIsLeader
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );

        StartMatchButton->SetIsEnabled(
            IsValid(LocalPlayerState) &&
            bIsLeader &&
            bCanStartMatch
        );
    }

    // 일반 플레이어만 준비 가능
    if (IsValid(ReadyButton))
    {
        ReadyButton->SetVisibility(
            bIsLeader
            ? ESlateVisibility::Collapsed
            : ESlateVisibility::Visible
        );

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
    int32 ReadyCount = 0;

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

        // 준비 완료 인원 집계
        if (YKPlayerState->IsReady())
        {
            ++ReadyCount;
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

    if (IsValid(CompactStatusText))
    {
        CompactStatusText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("%d/6명"),
                    TotalPlayerCount
                )
            )
        );
    }

    // 접힘 상태 준비 인원 표시
    if (IsValid(CompactReadyText))
    {
        CompactReadyText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("준비 %d명"),
                    ReadyCount
                )
            )
        );
    }

    // 펼침 상태 준비 인원 표시
    if (IsValid(ReadyStatusText))
    {
        ReadyStatusText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("준비 %d명"),
                    ReadyCount
                )
            )
        );
    }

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

void UYKLobbyWidget::OnCollapseButtonClicked()
{
    SetLobbyCollapsed(true);
}

void UYKLobbyWidget::OnExpandButtonClicked()
{
    SetLobbyCollapsed(false);
}

void UYKLobbyWidget::SetLobbyCollapsed(bool bCollapsed)
{
    if (!IsValid(ExpandedRoot) ||
        !IsValid(CollapsedRoot))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[LobbyUI] ExpandedRoot 또는 CollapsedRoot가 없습니다.")
        );

        return;
    }

    bIsLobbyCollapsed = bCollapsed;

    // 펼침 상태 UI
    ExpandedRoot->SetVisibility(
        bIsLobbyCollapsed
        ? ESlateVisibility::Collapsed
        : ESlateVisibility::Visible
    );

    // 접힘 상태 UI
    CollapsedRoot->SetVisibility(
        bIsLobbyCollapsed
        ? ESlateVisibility::Visible
        : ESlateVisibility::Collapsed
    );
}

void UYKLobbyWidget::RefreshRoomInfo()
{

    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    AYKLobbyGameState* LobbyGameState =
        World->GetGameState<AYKLobbyGameState>();

    if (!IsValid(LobbyGameState))
    {
        return;
    }

    // 방 이름 표시
    if (IsValid(RoomNameText))
    {
        const FString RoomName = LobbyGameState->GetRoomName();

        RoomNameText->SetText(
            FText::FromString(
                RoomName.IsEmpty() ? TEXT("방 이름 없음") : RoomName
            )
        );
    }

    // 방 코드 표시
    if (IsValid(RoomCodeText))
    {
        const FString RoomCode = LobbyGameState->GetRoomCode();

        RoomCodeText->SetText(
            FText::FromString(
                RoomCode.IsEmpty() ? TEXT("----") : RoomCode
            )
        );
    }

    // 방 코드가 있을 때만 복사 가능
    if (IsValid(CopyButton))
    {
        CopyButton->SetIsEnabled(
            !LobbyGameState->GetRoomCode().IsEmpty()
        );
    }
}

void UYKLobbyWidget::RefreshStartCondition()
{
    if (!IsValid(StartConditionText))
    {
        return;
    }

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

    const TArray<TObjectPtr<APlayerState>>& PlayerArray =
        CurrentGameState->PlayerArray;

    const int32 TotalPlayerCount = PlayerArray.Num();

    int32 Team0Count = 0;
    int32 Team1Count = 0;
    int32 NotReadyCount = 0;

    // 최소 인원 검사
    if (TotalPlayerCount < 6)
    {
        bCanStartMatch = false;

        StartConditionText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("플레이어 인원 부족 (%d/6)"),
                    TotalPlayerCount
                )
            )
        );

        return;
    }

    // 팀 인원 및 준비 상태 검사
    for (APlayerState* PlayerState : PlayerArray)
    {
        AYKPlayerState* YKPlayerState =
            Cast<AYKPlayerState>(PlayerState);

        if (!IsValid(YKPlayerState))
        {
            ++NotReadyCount;
            continue;
        }

        // 팀 인원 집계
        switch (YKPlayerState->GetTeamId())
        {
        case EYKTeam::Team0:
            ++Team0Count;
            break;

        case EYKTeam::Team1:
            ++Team1Count;
            break;

        default:
            break;
        }

        // 방장은 준비 검사에서 제외
        if (YKPlayerState->IsLeader())
        {
            continue;
        }

        // 일반 플레이어의 준비 상태 검사
        if (!YKPlayerState->IsReady())
        {
            ++NotReadyCount;
        }
    }

    // 준비 상태 검사
    if (NotReadyCount > 0)
    {
        bCanStartMatch = false;

        StartConditionText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("준비 대기 중 (%d명)"),
                    NotReadyCount
                )
            )
        );

        return;
    }

    // 팀 구성 검사
    if (Team0Count != 3 || Team1Count != 3)
    {
        bCanStartMatch = false;

        StartConditionText->SetText(
            FText::FromString(
                FString::Printf(
                    TEXT("팀 구성 불일치 (팀 0: %d/3 / 팀 1: %d/3)"),
                    Team0Count,
                    Team1Count
                )
            )
        );

        return;
    }

    // 모든 조건 충족
    bCanStartMatch = true;

    StartConditionText->SetText(
        FText::FromString(TEXT("게임 시작 가능!"))
    );
}

void UYKLobbyWidget::OnLeaveRoomButtonClicked()
{
    // GameInstance 확인
    UGameInstance* GameInstance = GetGameInstance();

    if (!IsValid(GameInstance))
    {
        return;
    }

    // SessionSubsystem 가져오기
    UYKSessionSubsystem* SessionSubsystem =
        GameInstance->GetSubsystem<UYKSessionSubsystem>();

    if (!IsValid(SessionSubsystem))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[LobbyUI] SessionSubsystem을 찾을 수 없습니다.")
        );

        return;
    }

    // 중복 클릭 방지
    if (IsValid(LeaveRoomButton))
    {
        LeaveRoomButton->SetIsEnabled(false);
    }

    // 방 나가기
    SessionSubsystem->LeaveRoom();
}

void UYKLobbyWidget::OnCopyRoomCodeClicked()
{
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    AYKLobbyGameState* LobbyGameState =
        World->GetGameState<AYKLobbyGameState>();

    if (!IsValid(LobbyGameState))
    {
        return;
    }

    const FString RoomCode = LobbyGameState->GetRoomCode();

    if (RoomCode.IsEmpty())
    {
        return;
    }

    // 클립보드에 방 코드 복사
    FPlatformApplicationMisc::ClipboardCopy(*RoomCode);

    UE_LOG(
        LogTemp,
        Log,
        TEXT("[LobbyUI] 방 코드 복사 완료: %s"),
        *RoomCode
    );
}