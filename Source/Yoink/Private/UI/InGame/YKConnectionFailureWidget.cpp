// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/InGame/YKConnectionFailureWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"

void UYKConnectionFailureWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(
			this,
			&UYKConnectionFailureWidget::HandleMainMenuButtonClicked
		);
	}
	else
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[ConnectionFailure] MainMenuButton is missing.")
		);
	}
}

// 연결 실패 메시지 설정
void UYKConnectionFailureWidget::SetErrorMessage(const FString& Message)
{
	if (ErrorMessageText)
	{
		ErrorMessageText->SetText(FText::FromString(Message));
	}
}

void UYKConnectionFailureWidget::HandleMainMenuButtonClicked()
{
	OnMainMenuRequested.Broadcast();
}