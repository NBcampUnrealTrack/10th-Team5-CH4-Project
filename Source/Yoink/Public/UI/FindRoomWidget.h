// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/YKSessionSubsystem.h"
#include "FindRoomWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class UYKMainMenuWidget;
class UYKRoomEntryWidget;

UCLASS()
class YOINK_API UFindRoomWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetParentMenuWidget(UYKMainMenuWidget* InParentMenu);

protected:

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// 방 목록을 표시할 영역
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> RoomList;

	// 검색 상태 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	// 새로고침 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RefreshButton;

	// 뒤로 가기 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BackButton;

	// 세션 서브시스템
	UPROPERTY()
	TObjectPtr<UYKSessionSubsystem> SessionSubsystem;

	// 버튼 이벤트
	UFUNCTION()
	void OnRefreshClicked();

	UFUNCTION()
	void OnBackClicked();

	// 방 검색 결과 수신
	UFUNCTION()
	void HandleRoomsFound(bool bSuccess, const TArray<FYKRoomInfo>& Rooms);

	// 검색 결과 화면 출력
	void UpdateRoomList(const TArray<FYKRoomInfo>& Rooms);

	UPROPERTY()
	TObjectPtr<UYKMainMenuWidget> ParentMenuWidget;

	// 방 하나를 표시하는 위젯 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKRoomEntryWidget> RoomEntryWidgetClass;

	// 방 참가 실패 결과 수신
	UFUNCTION()
	void HandleJoinRoomFailed(const FString& Reason);

	// 테스트용 가짜 방 데이터 생성
	void CreateDummyRooms();
};
