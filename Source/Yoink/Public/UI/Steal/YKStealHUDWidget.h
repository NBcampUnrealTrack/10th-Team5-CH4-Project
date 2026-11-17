// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKStealHUDWidget.generated.h"

class UTextBlock;
class AYKStealGameState;

UCLASS()
class YOINK_API UYKStealHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // 팀 점수 텍스트
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team0ScoreText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team1ScoreText;

    // 남은 시간 텍스트
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RemainingTimeText;

    // 현재 페이즈 텍스트
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PhaseText;

    // GameState 이벤트 연결
    void BindGameState();

    // 점수 변경 이벤트
    UFUNCTION()
    void HandlePublicScoresChanged();

    // 페이즈 변경 이벤트
    UFUNCTION()
    void HandlePhaseChanged();

    // UI 갱신
    void UpdateHUD();

    // 시간 표시 갱신
    void UpdateRemainingTime();

private:

    // UI 갱신 타이머
    FTimerHandle HUDUpdateTimer;

    // 이벤트 연결된 GameState
    TWeakObjectPtr<AYKStealGameState> BoundGameState;
	
};
