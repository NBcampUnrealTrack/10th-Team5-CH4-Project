// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/YKDataTables.h"
#include "YKResultWidget.generated.h"

class UTextBlock;
class UImage;
class UVerticalBox;
class UButton;

UCLASS()
class YOINK_API UYKResultWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:

    virtual void NativeConstruct() override;

    // -------------------------------------------------------
    // 상단 경기 결과
    // -------------------------------------------------------

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PhaseEndText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team0NameText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team0ScoreText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team1NameText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Team1ScoreText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ATeamWinnerBadgeText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> BTeamWinnerBadgeText;

    // 승리팀 이미지
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> ATeamWinnerImage;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> BTeamWinnerImage;


    // -------------------------------------------------------
    // MVP
    // -------------------------------------------------------

    /*UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> MVPCharacterImage;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> MVPPlayerNameText;*/


    // -------------------------------------------------------
    // 플레이어 통계
    // -------------------------------------------------------

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> PlayerListBox;


    // -------------------------------------------------------
    // 버튼
    // -------------------------------------------------------

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> ReturnToLobbyButton;


    // -------------------------------------------------------
    // MVP 가중치
    // -------------------------------------------------------

    UPROPERTY(EditDefaultsOnly, Category = "Result|MVP")
    float StolenValueWeight = 1.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Result|MVP")
    float StatusEffectWeight = 1.0f;



    // -------------------------------------------------------
    // 내부 함수
    // -------------------------------------------------------

    void UpdateMatchResult();
    void UpdateMVP();
    void UpdatePlayerStatistics();

    FString GetPhaseDisplayName(EYKPhase Phase) const;

    UFUNCTION()
    void HandleReturnToLobbyClicked();

public:

    // 경기 결과 갱신
    UFUNCTION(BlueprintCallable, Category = "Result")
    void RefreshResultDisplay();


};
