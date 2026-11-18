// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "YKLobbyWidget.generated.h"

class UVerticalBox;
class UTextBlock;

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

    UFUNCTION()
    void OnStartMatchButtonClicked();

private:
    // 플레이어 목록 갱신
    void RefreshPlayerList();

    // 플레이어 목록 갱신 타이머
    FTimerHandle RefreshTimerHandle;
};
