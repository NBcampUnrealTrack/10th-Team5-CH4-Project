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
class UEditableTextBox;
class UYKJoinRoomLoadingWidget;
class UYKJoinRoomFailureWidget;

UCLASS()
class YOINK_API UFindRoomWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetParentMenuWidget(UYKMainMenuWidget* InParentMenu);

	// 공개 방 참가 요청
	void HandleRoomEntryJoinRequested(int32 SearchIndex, const FString& RoomName);

	// 로딩 모달 취소 알림
	void HandleJoinCancelled();

	// 실패 모달이 닫혔을 때 호출
	void HandleJoinFailureClosed();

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

	// 비공개 방 코드 입력
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> RoomCodeInput;

	// 코드 참가 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> JoinByCodeButton;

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

	// 방 코드로 참가
	UFUNCTION()
	void OnJoinByCodeClicked();

	// 방 코드 검증
	bool ValidateRoomCode(const FString& RoomCode);

	// 코드 참가 진행 여부
	bool bIsJoiningByCode = false;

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

	// 로딩 모달 블루프린트 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKJoinRoomLoadingWidget> JoinLoadingWidgetClass;

	// 현재 표시 중인 로딩 모달
	UPROPERTY()
	TObjectPtr<UYKJoinRoomLoadingWidget> JoinLoadingWidget;

	// 참가 진행 여부 (공개/비공개 공통)
	bool bIsJoiningRoom = false;

	// 로딩 모달 표시
	void ShowJoinLoading(const FString& RoomName);

	// 로딩 모달 제거
	void HideJoinLoading();

	// 실패 모달 블루프린트 클래스
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UYKJoinRoomFailureWidget> JoinFailureWidgetClass;

	// 현재 표시 중인 실패 모달
	UPROPERTY()
	TObjectPtr<UYKJoinRoomFailureWidget> JoinFailureWidget;

	// 실패 모달 표시
	void ShowJoinFailure(const FString& Reason);
};
