// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "YKLobbyWidget.generated.h"

class UVerticalBox;
class UTextBlock;
class UCanvasPanel;

UCLASS()
class YOINK_API UYKLobbyWidget : public UUserWidget
{
	GENERATED_BODY()
	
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
};
