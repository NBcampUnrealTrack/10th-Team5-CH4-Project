// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKConnectionFailureWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMainMenuRequested);


UCLASS()
class YOINK_API UYKConnectionFailureWidget : public UUserWidget
{
	GENERATED_BODY()
	

protected:

	virtual void NativeConstruct() override;

	// 메인 메뉴 이동 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MainMenuButton;

	// 연결 실패 메시지
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ErrorMessageText;

	// 버튼 클릭 이벤트
	UFUNCTION()
	void HandleMainMenuButtonClicked();

public:

	// 연결 실패 메시지 설정
	void SetErrorMessage(const FString& Message);

	// 메인 메뉴 이동 요청 이벤트
	UPROPERTY(BlueprintAssignable, Category = "Connection Failure")
	FOnMainMenuRequested OnMainMenuRequested;
};
