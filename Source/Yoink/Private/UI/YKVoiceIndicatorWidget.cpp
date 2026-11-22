// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/YKVoiceIndicatorWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"

void UYKVoiceIndicatorWidget::SetLocalTalking(bool bNewLocalTalking)
{
	bLocalTalking = bNewLocalTalking;
	RefreshDisplay();
}

void UYKVoiceIndicatorWidget::SetRemoteTalkerNames(const TArray<FString>& NewNames)
{
	RemoteTalkerNames = NewNames;
	RefreshDisplay();
}

TSharedRef<SWidget> UYKVoiceIndicatorWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget == nullptr)
	{
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));

		TalkerNamesText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TalkerNamesText"));
		TalkerNamesText->SetJustification(ETextJustify::Center);
		FSlateFontInfo NamesFont = TalkerNamesText->GetFont();
		NamesFont.Size = 14;
		TalkerNamesText->SetFont(NamesFont);
		TalkerNamesText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		TalkerNamesText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
		Root->AddChildToVerticalBox(TalkerNamesText)->SetHorizontalAlignment(HAlign_Center);

		MicImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MicImage"));
		//Slate가 만들어지기 전이라 SetDesiredSizeOverride 대신 브러시 크기로 정함
		FSlateBrush MicBrush;
		MicBrush.SetResourceObject(MicTexture);
		MicBrush.ImageSize = FVector2D(56.0f, 56.0f);
		MicImage->SetBrush(MicBrush);
		Root->AddChildToVerticalBox(MicImage)->SetHorizontalAlignment(HAlign_Center);

		WidgetTree->RootWidget = Root;
	}

	TSharedRef<SWidget> Result = Super::RebuildWidget();
	RefreshDisplay();
	return Result;
}

void UYKVoiceIndicatorWidget::RefreshDisplay()
{
	if (!MicImage || !TalkerNamesText)
	{
		return;
	}

	MicImage->SetVisibility(bLocalTalking && MicTexture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (RemoteTalkerNames.IsEmpty())
	{
		TalkerNamesText->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		TalkerNamesText->SetText(FText::FromString(FString::Join(RemoteTalkerNames, TEXT(", "))));
		TalkerNamesText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}
