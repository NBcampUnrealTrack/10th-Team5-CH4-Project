// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKJoinRoomFailureWidget.generated.h"

class UButton;
class UTextBlock;
class UFindRoomWidget;

UCLASS()
class YOINK_API UYKJoinRoomFailureWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:

	virtual void NativeConstruct() override;

	// 실패 사유
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FailureReasonText;

	// 닫기 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	// 부모 방 목록 위젯
	UPROPERTY()
	TObjectPtr<UFindRoomWidget> ParentFindRoomWidget;

	UFUNCTION()
	void OnCloseClicked();

public:

	// 실패 사유 설정
	void SetFailureReason(const FString& Reason);

	// 부모 위젯 설정
	void SetParentFindRoomWidget(UFindRoomWidget* InParent);
};
