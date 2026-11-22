// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKStealItemHUDWidget.generated.h"

class UTextBlock;

UCLASS()
class YOINK_API UYKStealItemHUDWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:
	virtual void NativeConstruct() override;

    // 아이템 줍기 안내
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PickupPromptText;

    // 아이템 생성 안내
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> GeneratePromptText;

public:
    // E 키 안내 표시 / 숨김
    UFUNCTION(BlueprintCallable, Category = "Steal Item HUD")
    void SetPickupPromptVisible(bool bVisible);

    // G 키 안내 표시 / 숨김
    UFUNCTION(BlueprintCallable, Category = "Steal Item HUD")
    void SetGeneratePromptVisible(bool bVisible);
};
