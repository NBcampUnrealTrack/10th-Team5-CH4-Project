// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/YKSessionSubsystem.h"
#include "YKRoomEntryWidget.generated.h"

class UButton;
class UTextBlock;
class UFindRoomWidget;

UCLASS()
class YOINK_API UYKRoomEntryWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:

    // 방 정보 설정
    void SetRoomInfo(const FYKRoomInfo& InRoomInfo);

    // 부모 FindRoomWidget 설정
    void SetParentFindRoomWidget(UFindRoomWidget* InParentWidget);

protected:

    virtual void NativeConstruct() override;

    // 방 이름
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RoomNameText;

    // 현재 인원 / 최대 인원
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PlayerCountText;

    // 방 상태
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> RoomStateText;

    // 핑
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PingText;

    // 참가 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> JoinButton;

    // 방 정보
    UPROPERTY()
    FYKRoomInfo RoomInfo;

    // 부모 FindRoomWidget
    UPROPERTY()
    TObjectPtr<UFindRoomWidget> ParentFindRoomWidget;

    UFUNCTION()
    void OnJoinClicked();
};
