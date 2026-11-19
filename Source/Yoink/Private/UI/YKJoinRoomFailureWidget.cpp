// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YKJoinRoomFailureWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/FindRoomWidget.h"

void UYKJoinRoomFailureWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(
			this,
			&UYKJoinRoomFailureWidget::OnCloseClicked
		);
	}
}

void UYKJoinRoomFailureWidget::SetFailureReason(
	const FString& Reason)
{
	if (FailureReasonText)
	{
		FailureReasonText->SetText(
			FText::FromString(Reason)
		);
	}
}

void UYKJoinRoomFailureWidget::SetParentFindRoomWidget(
	UFindRoomWidget* InParent)
{
	ParentFindRoomWidget = InParent;
}

void UYKJoinRoomFailureWidget::OnCloseClicked()
{
	if (ParentFindRoomWidget)
	{
		ParentFindRoomWidget->HandleJoinFailureClosed();
	}

	RemoveFromParent();
}