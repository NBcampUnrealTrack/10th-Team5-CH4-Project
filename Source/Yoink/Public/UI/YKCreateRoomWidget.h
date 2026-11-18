// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/YKSessionSubsystem.h"
#include "YKCreateRoomWidget.generated.h"

class UButton;
class UEditableTextBox;
class UTextBlock;
class UYKMainMenuWidget;


UCLASS()
class YOINK_API UYKCreateRoomWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:

    void SetParentMenuWidget(UYKMainMenuWidget* InParentMenu);

protected:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // 방 이름 입력
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> RoomNameInput;

    // 상태 표시
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> StatusText;

    // 방 생성 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CreateButton;

    // 취소 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> CancelButton;

    // 세션 시스템
    UPROPERTY()
    TObjectPtr<UYKSessionSubsystem> SessionSubsystem;

    // 부모 메뉴
    UPROPERTY()
    TObjectPtr<UYKMainMenuWidget> ParentMenuWidget;

    // 생성 진행 여부
    bool bIsCreatingRoom = false;

    // 버튼 이벤트
    UFUNCTION()
    void OnCreateClicked();

    UFUNCTION()
    void OnCancelClicked();

    // 세션 검색 결과
    UFUNCTION()
    void HandleRoomsFound(
        bool bSuccess,
        const TArray<FYKRoomInfo>& Rooms
    );

    // 방 생성 및 참가 실패
    UFUNCTION()
    void HandleJoinRoomFailed(const FString& Reason);

    // 방 이름 검증
    bool ValidateRoomName(const FString& RoomName);

    // 공개 설정 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PublicButton;

    // 비공개 설정 버튼
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PrivateButton;

    // 방 코드 입력
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> RoomCodeInput;

    // 공개 여부
    bool bIsPrivateRoom = false;

    // 공개 버튼 이벤트
    UFUNCTION()
    void OnPublicClicked();

    // 비공개 버튼 이벤트
    UFUNCTION()
    void OnPrivateClicked();

    // 공개 설정에 따른 UI 변경
    void UpdatePrivacyUI();

};
