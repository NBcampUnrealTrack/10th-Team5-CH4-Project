// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/YKPlayerState.h"
#include "YKDayPhaseWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UVerticalBox;

class AYKStealGameState;
class APlayerState;
class UYKStrategyEntryWidget;

UCLASS()
class YOINK_API UYKDayPhaseWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // 남은 시간 텍스트
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RemainingTimeText;

    // 팀 점수
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team0ScoreText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team1ScoreText;

    // 남은 시간 Progress Bar
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UProgressBar> PhaseProgressBar;

    // 플레이어 목록을 표시할 VerticalBox
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> PlayerStrategyList;

    // 플레이어별 Entry Widget 클래스
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UYKStrategyEntryWidget> StrategyEntryWidgetClass;

    // GameState 연결
    void BindGameState();

    // 점수 변경 이벤트
    UFUNCTION()
    void HandlePublicScoresChanged();

    // 페이즈 변경 이벤트
    UFUNCTION()
    void HandlePhaseChanged();

    // UI 갱신
    void UpdateDayPhaseUI();

    // 남은 시간 갱신
    void UpdateRemainingTime();

    // 플레이어 목록 갱신
    void UpdatePlayerList();

private:

    // UI 갱신 타이머
    FTimerHandle UIUpdateTimer;

    // 연결된 GameState
    TWeakObjectPtr<AYKStealGameState> BoundGameState;

    // 현재 UI에 표시하고 있는 플레이어 목록
    TArray<TWeakObjectPtr<APlayerState>> DisplayedPlayerStates;
};
