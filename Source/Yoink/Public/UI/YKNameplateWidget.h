// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKNameplateWidget.generated.h"

class UTextBlock;

//누리 서버: 로비에서 다른 플레이어 머리 위에 뜨는 이름표. 글자 하나라 WBP 없이 C++에서 트리를 만듦
UCLASS()
class YOINK_API UYKNameplateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPlayerName(const FString& NewPlayerName);

protected:
	//WBP가 없어서 트리가 비어 있음 → Slate 위젯을 만들기 직전에 글자 하나를 루트로 넣음
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	//위젯이 만들어지기 전에 이름이 먼저 올 수 있어서 보관
	FString PlayerName;
};
