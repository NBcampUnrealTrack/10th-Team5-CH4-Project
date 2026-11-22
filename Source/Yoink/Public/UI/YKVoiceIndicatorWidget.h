// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKVoiceIndicatorWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;

//누리 서버: 보이스 표시. 평소엔 안 보이고, 내 목소리가 실제로 나가면 마이크 아이콘, 다른 사람이 말하면 이름을 띄움
//글자와 아이콘뿐이라 WBP 없이 C++에서 트리를 만듦 (이미지는 BP_YKPlayerController에서 받음)
UCLASS()
class YOINK_API UYKVoiceIndicatorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetMicTexture(UTexture2D* NewMicTexture) { MicTexture = NewMicTexture; }
	void SetLocalTalking(bool bNewLocalTalking);
	void SetRemoteTalkerNames(const TArray<FString>& NewNames);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void RefreshDisplay();

	UPROPERTY()
	TObjectPtr<UImage> MicImage;

	UPROPERTY()
	TObjectPtr<UTextBlock> TalkerNamesText;

	UPROPERTY()
	TObjectPtr<UTexture2D> MicTexture;

	bool bLocalTalking = false;

	TArray<FString> RemoteTalkerNames;
};
