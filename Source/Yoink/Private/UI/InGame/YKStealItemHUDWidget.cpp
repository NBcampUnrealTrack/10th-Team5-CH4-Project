// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/InGame/YKStealItemHUDWidget.h"
#include "Components/TextBlock.h"

void UYKStealItemHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // 처음에는 두 안내 모두 숨김
    SetPickupPromptVisible(false);
    SetGeneratePromptVisible(false);
}

void UYKStealItemHUDWidget::SetPickupPromptVisible(bool bVisible)
{
    UWidget* Target = PickupPromptPanel ? PickupPromptPanel.Get() : PickupPromptText.Get();
    if (Target)
    {
        Target->SetVisibility(
            bVisible
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );
    }
}

void UYKStealItemHUDWidget::SetGeneratePromptVisible(bool bVisible)
{
    UWidget* Target = GeneratePromptPanel ? GeneratePromptPanel.Get() : GeneratePromptText.Get();
    if (Target)
    {
        Target->SetVisibility(
            bVisible
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );
    }
}
