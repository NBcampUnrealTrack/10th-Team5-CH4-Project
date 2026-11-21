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
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/WidgetComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "EngineUtils.h"
#include "UI/YKNameplateWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"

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

    //누리 서버: 채팅 입력 연결. 채팅칸 안에 입력칸/안내 글자가 같이 들어 있을 수 있어서 ClearChildren은 쓰지 않음
    if (IsValid(ChatInput))
    {
        ChatInput->OnTextCommitted.AddDynamic(this, &UYKLobbyWidget::OnChatTextCommitted);

        //입력칸 기본값은 Enter 확정 직후 키보드 포커스를 "아무 데도 없음"으로 지움 (SlateEditableTextLayout.cpp 1673-1675)
        //→ 우리가 OnChatTextCommitted에서 게임 화면으로 돌려준 포커스까지 지워져서 다음 Enter가 안 먹었음. 포커스는 우리가 직접 옮김
        ChatInput->SetClearKeyboardFocusOnCommit(false);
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

    //누리 서버: GameState는 위젯보다 오래 살 수 있음 → 사라진 위젯을 부르지 않게 등록 해제
    if (IsValid(ChatInput))
    {
        ChatInput->OnTextCommitted.RemoveDynamic(this, &UYKLobbyWidget::OnChatTextCommitted);
    }

    if (AYKLobbyGameState* LobbyGameState = GetWorld() ? GetWorld()->GetGameState<AYKLobbyGameState>() : nullptr)
    {
        LobbyGameState->OnChatMessageReceived.RemoveDynamic(this, &UYKLobbyWidget::OnChatMessageReceived);
    }
    bChatBound = false;

    Super::NativeDestruct();
}

void UYKLobbyWidget::RefreshPlayerList()
{
    TryBindChat();
    RefreshNameplates();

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

void UYKLobbyWidget::TryBindChat()
{
    if (bChatBound)
    {
        return;
    }

    AYKLobbyGameState* LobbyGameState = GetWorld() ? GetWorld()->GetGameState<AYKLobbyGameState>() : nullptr;
    if (!IsValid(LobbyGameState))
    {
        return;
    }

    LobbyGameState->OnChatMessageReceived.AddUniqueDynamic(this, &UYKLobbyWidget::OnChatMessageReceived);
    bChatBound = true;
    UE_LOG(LogTemp, Log, TEXT("[LobbyChat] 채팅 받기 연결됨"));
}

void UYKLobbyWidget::FocusChatInput()
{
    UE_LOG(LogTemp, Log, TEXT("[LobbyChat] Enter: 입력칸 %s, 화면에 있음 %d"), IsValid(ChatInput) ? TEXT("있음") : TEXT("없음"), IsInViewport());
    if (!IsValid(ChatInput) || !IsInViewport() || !GetWorld())
    {
        return;
    }

    //Enter 키 처리 도중에 포커스를 옮기면 게임 화면(뷰포트)이 키 처리를 끝내면서 포커스를 다시 가져감
    //→ 한 프레임 뒤에 옮김 (UE 포럼: 커밋 후 SetKeyboardFocus가 두 번째부터 안 먹는 문제)
    TWeakObjectPtr<UEditableTextBox> WeakChatInput = ChatInput;
    GetWorld()->GetTimerManager().SetTimerForNextTick([WeakChatInput]()
    {
        if (WeakChatInput.IsValid())
        {
            WeakChatInput->SetKeyboardFocus();
            UE_LOG(LogTemp, Log, TEXT("[LobbyChat] 입력칸 포커스: %d"), WeakChatInput->HasKeyboardFocus());
        }
    });
}

void UYKLobbyWidget::OnChatTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
    UE_LOG(LogTemp, Log, TEXT("[LobbyChat] 입력 확정: %s (방법 %d)"), *Text.ToString(), static_cast<int32>(CommitMethod));
    if (CommitMethod == ETextCommit::OnEnter)
    {
        const FString Message = Text.ToString().TrimStartAndEnd();
        AYKPlayerController* PlayerController = Cast<AYKPlayerController>(GetOwningPlayer());
        if (!Message.IsEmpty() && PlayerController)
        {
            PlayerController->CTS_SendChatMessage(Message);
        }
        ChatInput->SetText(FText::GetEmpty());
    }

    //Enter로 보냈든 ESC로 취소했든 키보드를 게임으로 돌려줘야 WASD가 다시 캐릭터를 움직임
    //SetAllUserFocusToGameViewport는 Slate가 기억하는 뷰포트 하나(마지막에 등록된 것)로만 보냄 → PIE 창이 여러 개면 다른 창으로 감
    //그래서 이 위젯 주인(로컬 플레이어)의 뷰포트로 직접 보냄
    if (CommitMethod == ETextCommit::OnEnter || CommitMethod == ETextCommit::OnCleared)
    {
        const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
        const TSharedPtr<SViewport> OwnViewport = (LocalPlayer && LocalPlayer->ViewportClient) ? LocalPlayer->ViewportClient->GetGameViewportWidget() : nullptr;
        if (OwnViewport.IsValid())
        {
            FSlateApplication::Get().SetKeyboardFocus(OwnViewport);
        }
    }
}

void UYKLobbyWidget::OnChatMessageReceived(const FString& SenderName, const FString& Message)
{
    if (!IsValid(ChatHistoryPanel))
    {
        return;
    }

    UTextBlock* ChatLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    ChatLine->SetText(FText::FromString(FString::Printf(TEXT("%s: %s"), *SenderName, *Message)));
    FSlateFontInfo ChatFont = ChatLine->GetFont();
    ChatFont.Size = ChatLineFontSize;
    ChatLine->SetFont(ChatFont);
    ChatLine->SetColorAndOpacity(FSlateColor(ChatLineColor));
    ChatLine->SetAutoWrapText(true);
    ChatHistoryPanel->AddChild(ChatLine);
    ChatLines.Add(ChatLine);
    UE_LOG(LogTemp, Log, TEXT("[LobbyChat] 받음 %s: %s"), *SenderName, *Message);

    //내가 넣은 줄만 지움 (디자인에 있던 입력칸/안내 글자는 건드리지 않음)
    while (ChatLines.Num() > MaxChatLines)
    {
        ChatLines[0]->RemoveFromParent();
        ChatLines.RemoveAt(0);
    }

    //새 메시지가 보이게 맨 아래로. 다음 레이아웃 때 적용됨 (UScrollBox::ScrollToEnd)
    ChatHistoryPanel->ScrollToEnd();
}

void UYKLobbyWidget::RefreshNameplates()
{
    static const FName NameplateTag(TEXT("YKNameplate"));
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    for (TActorIterator<ACharacter> It(World); It; ++It)
    {
        ACharacter* LobbyCharacter = *It;
        //각 캐릭터 자기 PlayerState의 이름을 씀 (로컬 플레이어 것을 쓰면 모두 내 이름이 됨). 클라에선 PlayerState가 늦게 올 수 있어 다음 갱신 때 다시 봄
        const APlayerState* OwnerPlayerState = LobbyCharacter->GetPlayerState();
        if (!OwnerPlayerState || LobbyCharacter->IsLocallyControlled())
        {
            continue;
        }

        UWidgetComponent* Nameplate = LobbyCharacter->FindComponentByTag<UWidgetComponent>(NameplateTag);
        if (!Nameplate)
        {
            //내 화면에만 있는 컴포넌트 (복제 안 함). Screen 모드라 카메라 방향과 상관없이 정면으로 보임
            Nameplate = NewObject<UWidgetComponent>(LobbyCharacter);
            Nameplate->ComponentTags.Add(NameplateTag);
            Nameplate->SetWidgetSpace(EWidgetSpace::Screen);
            Nameplate->SetWidgetClass(UYKNameplateWidget::StaticClass());
            Nameplate->SetDrawAtDesiredSize(true);
            Nameplate->SetPivot(FVector2D(0.5f, 1.0f));
            Nameplate->SetupAttachment(LobbyCharacter->GetRootComponent());
            Nameplate->SetRelativeLocation(FVector(0.0f, 0.0f, LobbyCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 15.0f));
            Nameplate->RegisterComponent();
            Nameplate->InitWidget();
        }

        if (UYKNameplateWidget* NameplateWidget = Cast<UYKNameplateWidget>(Nameplate->GetUserWidgetObject()))
        {
            NameplateWidget->SetPlayerName(OwnerPlayerState->GetPlayerName());
        }
    }
}
