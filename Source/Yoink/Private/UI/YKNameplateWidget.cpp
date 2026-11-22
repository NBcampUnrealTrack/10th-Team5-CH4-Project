// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/YKNameplateWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

void UYKNameplateWidget::SetPlayerName(const FString& NewPlayerName)
{
	if (PlayerName == NewPlayerName)
	{
		return;
	}
	PlayerName = NewPlayerName;

	if (NameText)
	{
		NameText->SetText(FText::FromString(PlayerName));
	}
}

TSharedRef<SWidget> UYKNameplateWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget == nullptr)
	{
		NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NameText"));
		NameText->SetJustification(ETextJustify::Center);
		FSlateFontInfo NameFont = NameText->GetFont();
		NameFont.Size = 16;
		NameText->SetFont(NameFont);
		//밝은 바닥, 어두운 바닥 모두에서 읽히게 흰 글자 + 검은 그림자
		NameText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		NameText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		NameText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
		NameText->SetText(FText::FromString(PlayerName));
		WidgetTree->RootWidget = NameText;
	}
	return Super::RebuildWidget();
}
