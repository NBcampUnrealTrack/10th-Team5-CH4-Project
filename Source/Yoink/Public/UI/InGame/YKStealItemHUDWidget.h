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

    //누리 서버: 안내 판 전체(키캡 + 글자). WBP에 이 이름의 위젯이 있으면 글자 대신 판을 통째로 숨기고 보여 줌. 없으면 예전처럼 글자만
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> PickupPromptPanel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> GeneratePromptPanel;

public:
    // E 키 안내 표시 / 숨김
    UFUNCTION(BlueprintCallable, Category = "Steal Item HUD")
    void SetPickupPromptVisible(bool bVisible);

    // G 키 안내 표시 / 숨김
    UFUNCTION(BlueprintCallable, Category = "Steal Item HUD")
    void SetGeneratePromptVisible(bool bVisible);
};
