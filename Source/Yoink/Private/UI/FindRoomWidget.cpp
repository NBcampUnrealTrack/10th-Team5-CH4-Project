// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/FindRoomWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "UI/YKMainMenuWidget.h"
#include "UI/YKRoomEntryWidget.h"
#include "Components/EditableTextBox.h"
#include "UI/YKJoinRoomLoadingWidget.h"
#include "UI/YKJoinRoomFailureWidget.h"

void UFindRoomWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 버튼 이벤트 연결
	if (RefreshButton)
	{
		RefreshButton->OnClicked.AddUniqueDynamic(
			this, &UFindRoomWidget::OnRefreshClicked);
	}

	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(
			this, &UFindRoomWidget::OnBackClicked);
	}

	// 코드 참가 버튼
	if (JoinByCodeButton)
	{
		JoinByCodeButton->OnClicked.AddUniqueDynamic(
			this,
			&UFindRoomWidget::OnJoinByCodeClicked
		);
	}
	// 세션 서브시스템 가져오기
	if (GetGameInstance())
	{
		SessionSubsystem =
			GetGameInstance()->GetSubsystem<UYKSessionSubsystem>();
	}

	if (!SessionSubsystem)
	{
		if (StatusText)
		{
			StatusText->SetText(
				FText::FromString(TEXT("세션 시스템을 찾을 수 없습니다.")));
		}

		return;
	}

	// 방 검색 결과 이벤트 연결
	SessionSubsystem->OnRoomsFound.AddUniqueDynamic(
		this, &UFindRoomWidget::HandleRoomsFound);

	// 방 참가 실패 이벤트 연결
	SessionSubsystem->OnJoinRoomFailed.AddUniqueDynamic(
		this, &UFindRoomWidget::HandleJoinRoomFailed);

	// 화면이 열리면 자동 검색
	OnRefreshClicked();
	//테스트용 룸 더미 추후에 바꿔야함
	//CreateDummyRooms();


}

void UFindRoomWidget::NativeDestruct()
{
	// 화면이 닫힐 때 이벤트 연결 해제
	if (SessionSubsystem)
	{
		SessionSubsystem->OnRoomsFound.RemoveAll(this);
		SessionSubsystem->OnJoinRoomFailed.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UFindRoomWidget::OnRefreshClicked()
{
	if (!SessionSubsystem)
	{
		return;
	}

	if (StatusText)
	{
		StatusText->SetText(
			FText::FromString(TEXT("방 목록 검색 중...")));
	}

	if (RoomList)
	{
		RoomList->ClearChildren();
	}

	SessionSubsystem->FindRooms();
}

void UFindRoomWidget::OnBackClicked()
{
	// 방 목록 화면 제거
	RemoveFromParent();

	// 메인 메뉴 다시 표시
	if (ParentMenuWidget)
	{
		ParentMenuWidget->SetVisibility(
			ESlateVisibility::Visible
		);
	}
}

void UFindRoomWidget::HandleRoomsFound(
	bool bSuccess,
	const TArray<FYKRoomInfo>& Rooms)
{
	if (!StatusText)
	{
		return;
	}

	if (!bSuccess)
	{
		StatusText->SetText(
			FText::FromString(TEXT("방 목록을 불러오지 못했습니다.")));

		return;
	}

	if (Rooms.IsEmpty())
	{
		StatusText->SetText(
			FText::FromString(TEXT("현재 참가 가능한 방이 없습니다.")));

		return;
	}

	StatusText->SetText(
		FText::FromString(FString::Printf(
			TEXT("%d개의 방을 찾았습니다."), Rooms.Num())));

	UpdateRoomList(Rooms);
}

void UFindRoomWidget::UpdateRoomList(
	const TArray<FYKRoomInfo>& Rooms)
{
	if (!RoomList)
	{
		return;
	}

	if (!RoomEntryWidgetClass)
	{
		UE_LOG(LogTemp, Error,
			TEXT("RoomEntryWidgetClass가 설정되지 않았습니다."));
		return;
	}

	// 기존 방 목록 제거
	RoomList->ClearChildren();

	// 검색된 방마다 위젯 생성
	for (const FYKRoomInfo& Room : Rooms)
	{
		UYKRoomEntryWidget* RoomEntry =
			CreateWidget<UYKRoomEntryWidget>(
				GetOwningPlayer(),
				RoomEntryWidgetClass
			);

		if (!RoomEntry)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("방 목록 위젯 생성 실패"));
			continue;
		}

		// 방 정보 전달
		RoomEntry->SetRoomInfo(Room);
		RoomEntry->SetParentFindRoomWidget(this);

		// 방 목록에 추가
		UVerticalBoxSlot* RoomSlot =
			RoomList->AddChildToVerticalBox(RoomEntry);

		if (RoomSlot)
		{
			RoomSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		}
	}
}

void UFindRoomWidget::SetParentMenuWidget(
	UYKMainMenuWidget* InParentMenu)
{
	ParentMenuWidget = InParentMenu;
}

void UFindRoomWidget::HandleJoinRoomFailed(
	const FString& Reason)
{
	bIsJoiningRoom = false;

	// 로딩 모달 제거
	HideJoinLoading();

	// 코드 참가 버튼 다시 활성화
	if (JoinByCodeButton)
	{
		JoinByCodeButton->SetIsEnabled(true);
	}

	// 실패 모달 표시
	ShowJoinFailure(Reason);

	UE_LOG(LogTemp, Warning,
		TEXT("방 참가 실패: %s"),
		*Reason
	);
}

void UFindRoomWidget::OnJoinByCodeClicked()
{
	if (!SessionSubsystem || bIsJoiningRoom)
	{
		return;
	}

	if (!RoomCodeInput)
	{
		return;
	}

	const FString RoomCode =
		RoomCodeInput->GetText().ToString().TrimStartAndEnd();

	if (!ValidateRoomCode(RoomCode))
	{
		return;
	}

	bIsJoiningRoom = true;

	if (JoinByCodeButton)
	{
		JoinByCodeButton->SetIsEnabled(false);
	}

	ShowJoinLoading(TEXT("비공개 방"));

	if (!JoinLoadingWidget)
	{
		bIsJoiningRoom = false;

		if (JoinByCodeButton)
		{
			JoinByCodeButton->SetIsEnabled(true);
		}

		return;
	}

	SessionSubsystem->JoinRoomByCode(RoomCode);
}

bool UFindRoomWidget::ValidateRoomCode(
	const FString& RoomCode)
{
	if (RoomCode.Len() != 4)
	{
		if (StatusText)
		{
			StatusText->SetText(
				FText::FromString(TEXT("방 코드는 4자리입니다."))
			);
		}

		return false;
	}

	if (!RoomCode.IsNumeric())
	{
		if (StatusText)
		{
			StatusText->SetText(
				FText::FromString(TEXT("숫자 4자리를 입력해 주세요."))
			);
		}

		return false;
	}

	return true;
}

//로딩 모달 표시함수
void UFindRoomWidget::ShowJoinLoading(
	const FString& RoomName)
{
	if (JoinLoadingWidget)
	{
		return;
	}

	if (!JoinLoadingWidgetClass)
	{
		UE_LOG(LogTemp, Error,
			TEXT("JoinLoadingWidgetClass가 설정되지 않았습니다."));
		return;
	}

	APlayerController* PC = GetOwningPlayer();

	if (!PC)
	{
		return;
	}

	JoinLoadingWidget = CreateWidget<UYKJoinRoomLoadingWidget>(
		PC,
		JoinLoadingWidgetClass
	);

	if (!JoinLoadingWidget)
	{
		return;
	}

	JoinLoadingWidget->SetParentFindRoomWidget(this);
	JoinLoadingWidget->SetRoomName(RoomName);

	JoinLoadingWidget->AddToViewport(100);
}

//로딩모달제거함수
void UFindRoomWidget::HideJoinLoading()
{
	if (JoinLoadingWidget)
	{
		JoinLoadingWidget->RemoveFromParent();
		JoinLoadingWidget = nullptr;
	}
}

//공개 방 참가요청
void UFindRoomWidget::HandleRoomEntryJoinRequested(
	int32 SearchIndex,
	const FString& RoomName)
{
	if (!SessionSubsystem || bIsJoiningRoom)
	{
		return;
	}

	bIsJoiningRoom = true;

	ShowJoinLoading(RoomName);

	if (!JoinLoadingWidget)
	{
		bIsJoiningRoom = false;
		return;
	}

	SessionSubsystem->JoinRoom(SearchIndex);
}

void UFindRoomWidget::HandleJoinCancelled()
{
	bIsJoiningRoom = false;
	JoinLoadingWidget = nullptr;

	if (JoinByCodeButton)
	{
		JoinByCodeButton->SetIsEnabled(true);
	}

	if (StatusText)
	{
		StatusText->SetText(
			FText::FromString(TEXT("방 참가가 취소되었습니다."))
		);
	}
}

void UFindRoomWidget::ShowJoinFailure(
	const FString& Reason)
{
	if (JoinFailureWidget)
	{
		return;
	}

	if (!JoinFailureWidgetClass)
	{
		UE_LOG(LogTemp, Error,
			TEXT("JoinFailureWidgetClass가 설정되지 않았습니다."));

		return;
	}

	APlayerController* PC = GetOwningPlayer();

	if (!PC)
	{
		return;
	}

	JoinFailureWidget = CreateWidget<UYKJoinRoomFailureWidget>(
		PC,
		JoinFailureWidgetClass
	);

	if (!JoinFailureWidget)
	{
		return;
	}

	JoinFailureWidget->SetParentFindRoomWidget(this);
	JoinFailureWidget->SetFailureReason(Reason);

	JoinFailureWidget->AddToViewport(101);
}

void UFindRoomWidget::HandleJoinFailureClosed()
{
	JoinFailureWidget = nullptr;
}

void UFindRoomWidget::CreateDummyRooms()
{

	TArray<FYKRoomInfo> DummyRooms;

	// 1. 대기 중인 방
	FYKRoomInfo Room1;
	Room1.RoomName = TEXT("도둑들 모여라");
	Room1.CurrentPlayers = 3;
	Room1.MaxPlayers = 6;
	Room1.PingMs = 28;
	Room1.bInGame = false;
	Room1.SearchIndex = 0;

	DummyRooms.Add(Room1);

	// 2. 인원이 가득 찬 방
	FYKRoomInfo Room2;
	Room2.RoomName = TEXT("친구들과 한판");
	Room2.CurrentPlayers = 6;
	Room2.MaxPlayers = 6;
	Room2.PingMs = 42;
	Room2.bInGame = false;
	Room2.SearchIndex = 1;

	DummyRooms.Add(Room2);

	// 3. 게임 진행 중인 방
	FYKRoomInfo Room3;
	Room3.RoomName = TEXT("이미 시작한 게임");
	Room3.CurrentPlayers = 4;
	Room3.MaxPlayers = 6;
	Room3.PingMs = 51;
	Room3.bInGame = true;
	Room3.SearchIndex = 2;

	DummyRooms.Add(Room3);

	// 4. 인원이 적은 방
	FYKRoomInfo Room4;
	Room4.RoomName = TEXT("새로운 방");
	Room4.CurrentPlayers = 1;
	Room4.MaxPlayers = 6;
	Room4.PingMs = 65;
	Room4.bInGame = false;
	Room4.SearchIndex = 3;

	DummyRooms.Add(Room4);

	HandleRoomsFound(true, DummyRooms);
}
