// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKStrategyEntryWidget.generated.h"

class UTextBlock;
class APlayerState;

UCLASS()
class YOINK_API UYKStrategyEntryWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:

    // 플레이어 정보 설정
    UFUNCTION(BlueprintCallable, Category = "Strategy")
    void SetPlayerInfo(APlayerState* InPlayerState);

    // 작전 선택 정보 설정
    UFUNCTION(BlueprintCallable, Category = "Strategy")
    void SetStrategyText(const FText& InStrategyText);

protected:

    // 플레이어 이름
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PlayerNameText;

    // 선택한 작전
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> StrategyText;
};
