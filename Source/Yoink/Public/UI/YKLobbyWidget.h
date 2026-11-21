// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Types/SlateEnums.h"
#include "YKLobbyWidget.generated.h"

class UVerticalBox;
class UTextBlock;
class UCanvasPanel;
class UEditableTextBox;
class UScrollBox;

UCLASS()
class YOINK_API UYKLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    //누리 서버: Enter를 누르면 채팅 입력칸으로 포커스 이동 (PlayerController가 부름)
    void FocusChatInput();

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // 팀 0 플레이어 목록
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> Team0PlayerList;

    // 팀 1 플레이어 목록
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> Team1PlayerList;

    // 현재 로비 인원 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> LobbyStatusText;

    // 팀별 인원 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team0CountText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team1CountText;

    //준비 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ReadyButton;

    UFUNCTION()
    void OnReadyButtonClicked();

    // 준비 버튼 내부 텍스트
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ReadyButtonText;

    // 게임 시작 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> StartMatchButton;

    // 방 나가기 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> LeaveRoomButton;

    UFUNCTION()
    void OnLeaveRoomButtonClicked();

    UFUNCTION()
    void OnStartMatchButtonClicked();

    // 펼침 상태 UI
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UCanvasPanel> ExpandedRoot;

    // 접힘 상태 UI
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UCanvasPanel> CollapsedRoot;

    // 접기 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CollapseButton;

    // 펼치기 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ExpandButton;

    // 접힘 상태 인원 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> CompactStatusText;

    // 접힘 상태 준비 인원 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> CompactReadyText;

    // 접기 버튼 이벤트
    UFUNCTION()
    void OnCollapseButtonClicked();

    // 펼치기 버튼 이벤트
    UFUNCTION()
    void OnExpandButtonClicked();

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ReadyStatusText;

    // 방 이름
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RoomNameText;

    // 방 코드
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RoomCodeText;

    // 방 코드 복사 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CopyButton;

    // 방 코드 복사 이벤트
    UFUNCTION()
    void OnCopyRoomCodeClicked();

    //누리 서버: 채팅 입력칸 (WBP_Lobby의 ChatInput)
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> ChatInput;

    //누리 서버: 메시지만 쌓이는 목록 (입력칸과 분리된 ScrollBox, 높이 고정). 보통 게임 채팅 = 메시지 목록 + 입력 바 두 부분
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UScrollBox> ChatHistoryPanel;

    //Enter로 확정하면 서버로 보내고, ESC/다른 곳 클릭이면 보내지 않고 게임으로 돌아감
    UFUNCTION()
    void OnChatTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

    //LobbyGameState가 모든 클라에 방송한 채팅 한 줄을 받음
    UFUNCTION()
    void OnChatMessageReceived(const FString& SenderName, const FString& Message);

private:
    // 플레이어 목록 갱신
    void RefreshPlayerList();

    // 펼침 / 접힘 상태 적용
    void SetLobbyCollapsed(bool bCollapsed);

    // 현재 펼침 상태
    bool bIsLobbyCollapsed = false;


    // 플레이어 목록 갱신 타이머
    FTimerHandle RefreshTimerHandle;

    // 방 정보 갱신
    void RefreshRoomInfo();

    // 게임 시작 조건 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> StartConditionText;

    // 게임 시작 조건 갱신
    void RefreshStartCondition();

    // 게임 시작 가능 여부
    bool bCanStartMatch = false;

    //누리 서버: 클라에서는 위젯이 GameState보다 먼저 생길 수 있어서, 생길 때까지 목록 갱신 타이머에서 다시 시도
    void TryBindChat();

    //누리 서버: 로비 캐릭터 머리 위 이름표. 없으면 붙이고 있으면 이름만 갱신 (목록 갱신 타이머에서 부름)
    void RefreshNameplates();

    bool bChatBound = false;

    //스크롤로 지난 메시지를 볼 수 있게 남겨 두는 최대 줄 수. 넘으면 오래된 줄부터 지움
    UPROPERTY(EditDefaultsOnly, Category = "Chat")
    int32 MaxChatLines = 50;

    //채팅 한 줄 글자 크기와 색. 디자인에 맞춰 WBP_Lobby Class Defaults에서 조절
    UPROPERTY(EditDefaultsOnly, Category = "Chat")
    int32 ChatLineFontSize = 14;

    UPROPERTY(EditDefaultsOnly, Category = "Chat")
    FLinearColor ChatLineColor = FLinearColor(0.08f, 0.1f, 0.18f, 1.0f);

    UPROPERTY()
    TArray<TObjectPtr<UTextBlock>> ChatLines;
};
