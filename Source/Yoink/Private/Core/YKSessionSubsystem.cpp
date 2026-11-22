#include "Core/YKSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "Misc/Base64.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/LocalPlayer.h"

//세션 설정 키. 스팀으로 보낼 때 "이름_타입"이 되므로 이름에 _를 쓰면 안 됨
static const FName YKRoomNameKey(TEXT("YKROOMNAME"));
static const FName YKPlayerCountKey(TEXT("YKPLAYERS"));
static const FName YKInGameKey(TEXT("YKINGAME"));
static const FName YKRoomCodeKey(TEXT("YKROOMCODE"));
static const FName YKPrivateKey(TEXT("YKPRIVATE"));

//스팀 플러그인의 IP 필터 키 이름 (엔진 private 헤더 SEARCH_STEAM_HOSTIP와 같은 글자)
static const FName YKSteamHostIpKey(TEXT("SteamHostIp"));

//방 이름 최대 글자 수
static const int32 YKMaxRoomNameLength = 20;

//방 나가기 때 돌아갈 맵
static const TCHAR* YKTitleMapPath = TEXT("/Game/AYoink/Maps/L_Title");

void UYKSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	//실패 이벤트는 엔진 전체에 하나라 GEngine에 등록. 데디 서버는 클라 실패를 받을 일이 없음
	if (GEngine != nullptr && !IsRunningDedicatedServer())
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::OnNetworkFailed);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::OnTravelFailed);
	}
}

void UYKSessionSubsystem::Deinitialize()
{
	if (GEngine != nullptr)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}

	Super::Deinitialize();
}

FString UYKSessionSubsystem::ConsumeJoinFailureReason()
{
	FString Reason = PendingJoinFailureReason;
	PendingJoinFailureReason.Empty();
	return Reason;
}

void UYKSessionSubsystem::FindRooms()
{
	//검색 중에 또 누르면 엔진이 무시하고 결과도 안 줌. 진행 중이면 기다림
	if (FindSessionsHandle.IsValid()) { return; }

	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		//실패도 검색 끝과 같은 길로 보내서 방 만들기 대기도 같이 정리
		OnSessionsFound(false);
		return;
	}

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = false;
	//AppID 480은 전 세계 공용이라 남의 서버도 섞임. 넉넉히 받고 아래에서 우리 서버만 고름
	SessionSearch->MaxSearchResults = 100;
	if (!ServerIpFilter.IsEmpty())
	{
		SessionSearch->QuerySettings.Set(YKSteamHostIpKey, ServerIpFilter, EOnlineComparisonOp::Equals);
	}

	FindSessionsHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnSessionsFound));

	UE_LOG(LogTemp, Log, TEXT("[Session] 방 목록을 검색합니다. IP 필터: %s"), ServerIpFilter.IsEmpty() ? TEXT("없음") : *ServerIpFilter);
	if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef()))
	{
		OnSessionsFound(false);
	}
}

void UYKSessionSubsystem::JoinRoom(int32 SearchIndex)
{
	TravelToRoom(SearchIndex, FString());
}

void UYKSessionSubsystem::CreateRoom(const FString& RoomName, bool bIsPrivate)
{
	//예전 목록은 그사이 다른 사람이 차지했을 수 있어서 매번 새로 검색하고, 끝나면 TravelToEmptyRoom
	PendingCreateRoomName = RoomName;
	bPendingCreatePrivate = bIsPrivate;
	bCreateRoomAfterSearch = true;
	bJoinByCodeAfterSearch = false;
	FindRooms();
}

void UYKSessionSubsystem::JoinRoomByCode(const FString& RoomCode)
{
	//비공개 방은 목록에 없어서 매번 검색해서 코드로 찾음. 끝나면 TravelToCodeRoom
	PendingJoinRoomCode = RoomCode.TrimStartAndEnd();
	bJoinByCodeAfterSearch = true;
	bCreateRoomAfterSearch = false;
	FindRooms();
}

void UYKSessionSubsystem::TravelToCodeRoom(bool bSearchSucceeded)
{
	if (!bSearchSucceeded || !SessionSearch.IsValid())
	{
		OnJoinRoomFailed.Broadcast(TEXT("방 목록을 불러오지 못했습니다. 잠시 후 다시 시도해 주세요."));
		return;
	}

	for (int32 Index = 0; Index < SessionSearch->SearchResults.Num(); ++Index)
	{
		FString RoomCode;
		SessionSearch->SearchResults[Index].Session.SessionSettings.Get(YKRoomCodeKey, RoomCode);
		if (!RoomCode.IsEmpty() && RoomCode == PendingJoinRoomCode)
		{
			//서버도 코드를 다시 확인함 (CheckJoinAllowed)
			TravelToRoom(Index, FString::Printf(TEXT("?RoomCode=%s"), *PendingJoinRoomCode));
			return;
		}
	}

	OnJoinRoomFailed.Broadcast(TEXT("방 코드가 맞지 않습니다."));
}

void UYKSessionSubsystem::TravelToEmptyRoom(bool bSearchSucceeded)
{
	if (!bSearchSucceeded || !SessionSearch.IsValid())
	{
		OnJoinRoomFailed.Broadcast(TEXT("방 목록을 불러오지 못했습니다. 잠시 후 다시 시도해 주세요."));
		return;
	}

	const FString RoomName = PendingCreateRoomName;

	//빈 서버(0명, 대기 중) 중 첫 번째를 차지함
	for (int32 Index = 0; Index < SessionSearch->SearchResults.Num(); ++Index)
	{
		const FOnlineSessionSettings& Settings = SessionSearch->SearchResults[Index].Session.SessionSettings;

		int32 RoomPlayerCount = 0;
		bool bRoomInGame = false;
		if (!Settings.Get(YKPlayerCountKey, RoomPlayerCount)) { continue; }
		Settings.Get(YKInGameKey, bRoomInGame);

		if (RoomPlayerCount == 0 && !bRoomInGame)
		{
			//한글/공백이 접속 주소에서 깨지지 않게 Base64로 바꿔서 보냄
			const FString EncodedRoomName = FBase64::Encode(RoomName.Left(YKMaxRoomNameLength), EBase64Mode::UrlSafe);
			const TCHAR* PrivateOption = bPendingCreatePrivate ? TEXT("?Private") : TEXT("");
			TravelToRoom(Index, FString::Printf(TEXT("?RoomName=%s%s"), *EncodedRoomName, PrivateOption));
			return;
		}
	}

	OnJoinRoomFailed.Broadcast(TEXT("지금은 새 방을 만들 수 없어요. 모든 방이 사용 중이에요. 방 찾기에서 다른 방에 참가해 주세요."));
}

void UYKSessionSubsystem::CancelJoinRoom()
{
	//검색 끝나고 접속하려던 방 만들기/코드 입장도 같이 취소
	bCreateRoomAfterSearch = false;
	bJoinByCodeAfterSearch = false;
	bJoinSessionPending = false;

	UWorld* World = GetGameInstance()->GetWorld();
	if (GEngine == nullptr || World == nullptr) { return; }

	//엔진이 접속 실패 때 쓰는 것과 같은 정리 (UnrealEngine.cpp 15544). 연결을 닫고 대기 중인 접속을 지움
	GEngine->CancelPending(World);

	//스스로 취소했으니 타이틀에서 옛 실패 팝업이 뜨지 않게 남은 이유도 비움
	PendingJoinFailureReason.Empty();
	UE_LOG(LogTemp, Log, TEXT("[Session] 입장을 취소했습니다."));
}

void UYKSessionSubsystem::LeaveRoom()
{
	APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
	if (PlayerController == nullptr) { return; }

	//로컬 맵을 열면 서버 연결이 끊기고, 서버는 Logout으로 인원을 줄임
	UE_LOG(LogTemp, Log, TEXT("[Session] 방을 나갑니다."));
	PlayerController->ClientTravel(YKTitleMapPath, TRAVEL_Absolute);
}

void UYKSessionSubsystem::RegisterServer(int32 MaxPlayers)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[Session] 온라인 서비스가 없어 방을 등록하지 못했습니다."));
		return;
	}

	bIsInGame = false;
	MaxRoomPlayers = MaxPlayers;

	//경기 끝나고 로비로 돌아온 경우: 이미 등록돼 있으니 "대기 중"만 다시 알림
	if (SessionInterface->GetSessionSettings(NAME_GameSession) != nullptr)
	{
		PushRoomState();
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.bIsDedicated = true;
	Settings.bIsLANMatch = false;
	//스팀에서는 이 둘이 같아야 함. false = 로비가 아니라 서버 목록에 등록
	Settings.bUsesPresence = false;
	Settings.bUseLobbiesIfAvailable = false;
	Settings.bShouldAdvertise = true;
	Settings.NumPublicConnections = MaxPlayers;
	//ViaPingOnly = 서버 rules로만 보냄. 태그 128자 제한에 안 걸림
	Settings.Set(YKRoomNameKey, FString(), EOnlineDataAdvertisementType::ViaPingOnly);
	Settings.Set(YKPlayerCountKey, 0, EOnlineDataAdvertisementType::ViaPingOnly);
	Settings.Set(YKInGameKey, false, EOnlineDataAdvertisementType::ViaPingOnly);
	Settings.Set(YKRoomCodeKey, FString(), EOnlineDataAdvertisementType::ViaPingOnly);
	Settings.Set(YKPrivateKey, false, EOnlineDataAdvertisementType::ViaPingOnly);

	CreateSessionHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnSessionCreated));

	UE_LOG(LogTemp, Log, TEXT("[Session] 스팀에 방 등록을 시작합니다. 최대 %d명"), MaxPlayers);
	SessionInterface->CreateSession(0, NAME_GameSession, Settings);
}

void UYKSessionSubsystem::ClaimRoom(const FString& EncodedRoomName, bool bIsPrivate)
{
	if (!CurrentRoomName.IsEmpty() || EncodedRoomName.IsEmpty()) { return; }

	FString DecodedRoomName;
	if (!FBase64::Decode(EncodedRoomName, DecodedRoomName, EBase64Mode::UrlSafe))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Session] 방 이름을 읽지 못했습니다: %s"), *EncodedRoomName);
		return;
	}

	CurrentRoomName = DecodedRoomName.Left(YKMaxRoomNameLength);
	bIsPrivateRoom = bIsPrivate;

	//모든 방에 4자리 코드. 서버마다 따로 뽑아서 드물게 겹칠 수 있음 (서버 몇 대면 무시할 수준)
	CurrentRoomCode = FString::Printf(TEXT("%04d"), FMath::RandRange(0, 9999));
	UE_LOG(LogTemp, Log, TEXT("[Session] 방이 정해졌습니다: '%s', 코드 %s, %s"), *CurrentRoomName, *CurrentRoomCode, bIsPrivateRoom ? TEXT("비공개") : TEXT("공개"));
}

void UYKSessionSubsystem::NotifyPlayerCountChanged(int32 NewPlayerCount)
{
	CurrentPlayerCount = NewPlayerCount;

	//다 나가면 빈 서버로 돌아가서 다음 사람이 "방 만들기"로 차지할 수 있음
	if (CurrentPlayerCount <= 0)
	{
		CurrentRoomName.Empty();
		CurrentRoomCode.Empty();
		bIsPrivateRoom = false;
	}

	PushRoomState();
}

void UYKSessionSubsystem::NotifyMatchStarted()
{
	bIsInGame = true;
	PushRoomState();
}

FString UYKSessionSubsystem::CheckJoinAllowed(const FString& Options) const
{
	//스팀에 등록된 데디 서버에서만 검사 (PIE, 리슨 서버는 그대로 통과)
	if (!bSessionCreated) { return FString(); }

	if (bIsInGame) { return TEXT("이미 게임 중인 방입니다."); }

	if (CurrentPlayerCount >= MaxRoomPlayers) { return TEXT("방이 꽉 찼습니다."); }

	//방 만들기(?RoomName=)로 왔는데 이미 주인이 있는 방
	const bool bWantsNewRoom = UGameplayStatics::HasOption(Options, TEXT("RoomName"));
	if (bWantsNewRoom && (CurrentPlayerCount > 0 || !CurrentRoomName.IsEmpty()))
	{
		return TEXT("이미 사용 중인 방입니다.");
	}

	//비공개 방은 코드를 아는 사람만 (IP를 알아도 코드 없이는 못 들어옴). 방을 만드는 사람은 위에서 빈 방일 때만 통과
	if (bIsPrivateRoom && !bWantsNewRoom && UGameplayStatics::ParseOption(Options, TEXT("RoomCode")) != CurrentRoomCode)
	{
		return TEXT("방 코드가 맞지 않습니다.");
	}

	return FString();
}

IOnlineSessionPtr UYKSessionSubsystem::GetSessionInterface() const
{
	IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();
	if (OnlineSubsystem == nullptr) { return nullptr; }

	return OnlineSubsystem->GetSessionInterface();
}

void UYKSessionSubsystem::TravelToRoom(int32 SearchIndex, const FString& TravelOptions)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid() || !SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(SearchIndex))
	{
		OnJoinRoomFailed.Broadcast(TEXT("방 정보가 없습니다. 목록을 새로고침해 주세요."));
		return;
	}

	const FOnlineSessionSearchResult& Result = SessionSearch->SearchResults[SearchIndex];

	//목록을 받은 시점 기준으로 확인 (그사이 바뀌었을 수 있음)
	int32 RoomPlayerCount = 0;
	bool bRoomInGame = false;
	Result.Session.SessionSettings.Get(YKPlayerCountKey, RoomPlayerCount);
	Result.Session.SessionSettings.Get(YKInGameKey, bRoomInGame);

	if (bRoomInGame)
	{
		OnJoinRoomFailed.Broadcast(TEXT("이미 게임 중인 방입니다."));
		return;
	}

	if (RoomPlayerCount >= Result.Session.SessionSettings.NumPublicConnections)
	{
		OnJoinRoomFailed.Broadcast(TEXT("방이 꽉 찼습니다."));
		return;
	}

	//새로 시도하니 지난 실패 이유는 버림 (UI가 안 꺼내 갔어도 이번 결과가 우선)
	PendingJoinFailureReason.Empty();

	JoinSessionAndTravel(Result, TravelOptions);
}

void UYKSessionSubsystem::JoinSessionAndTravel(const FOnlineSessionSearchResult& Result, const FString& TravelOptions)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid()) { return; }

	PendingJoinResult = Result;
	PendingTravelOptions = TravelOptions;
	bJoinSessionPending = true;

	//전에 들어갔던 방 세션이 남아 있으면 먼저 지움. 같은 이름으로 두 번은 못 들어감 (OnlineSessionInterfaceSteam.cpp 932)
	//스팀은 세션을 비동기로 지워서(DestroyInternetSession이 IO_PENDING) 다 지워진 뒤 참가
	if (SessionInterface->GetNamedSession(NAME_GameSession) != nullptr)
	{
		UE_LOG(LogTemp, Log, TEXT("[Session] 이전 방 세션을 정리합니다."));
		SessionInterface->DestroySession(NAME_GameSession, FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnOldSessionDestroyed));
		return;
	}

	JoinPendingSession();
}

void UYKSessionSubsystem::OnOldSessionDestroyed(FName SessionName, bool bWasSuccessful)
{
	JoinPendingSession();
}

void UYKSessionSubsystem::JoinPendingSession()
{
	//기다리는 사이 입장 취소를 눌렀으면 참가하지 않음
	if (!bJoinSessionPending) { return; }

	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid()) { return; }

	//스팀은 참가할 때 내 마이크와 같은 방 사람들의 목소리를 보이스에 등록함 (OnlineSessionInterfaceSteam.cpp 926, 1409)
	JoinSessionHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnSessionJoined));

	const ULocalPlayer* LocalPlayer = GetGameInstance()->GetFirstGamePlayer();
	SessionInterface->JoinSession(LocalPlayer != nullptr ? LocalPlayer->GetControllerId() : 0, NAME_GameSession, PendingJoinResult);
}

void UYKSessionSubsystem::OnSessionJoined(FName SessionName, EOnJoinSessionCompleteResult::Type JoinResult)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid()) { return; }

	SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionHandle);

	if (!bJoinSessionPending) { return; }
	bJoinSessionPending = false;

	FString Address;
	const bool bJoined = JoinResult == EOnJoinSessionCompleteResult::Success && SessionInterface->GetResolvedConnectString(NAME_GameSession, Address);
	if (!bJoined)
	{
		//세션 참가가 안 돼도 게임은 하게 검색 결과 주소로 바로 접속. 이때는 보이스만 안 됨
		UE_LOG(LogTemp, Warning, TEXT("[Session] 스팀 방 세션 참가 실패(%s). 보이스 없이 접속합니다."), LexToString(JoinResult));
		if (!SessionInterface->GetResolvedConnectString(PendingJoinResult, NAME_GamePort, Address))
		{
			OnJoinRoomFailed.Broadcast(TEXT("방 주소를 찾지 못했습니다."));
			return;
		}
	}

	TravelToAddress(Address + PendingTravelOptions);
}

void UYKSessionSubsystem::TravelToAddress(const FString& Address)
{
	APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
	if (PlayerController == nullptr)
	{
		OnJoinRoomFailed.Broadcast(TEXT("플레이어를 찾지 못했습니다."));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Session] %s 서버로 접속합니다."), *Address);
	PlayerController->ClientTravel(Address, TRAVEL_Absolute);
}

void UYKSessionSubsystem::PushRoomState()
{
	//등록이 끝나기 전이면 OnSessionCreated에서 한 번에 보냄
	if (!bSessionCreated) { return; }

	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid()) { return; }

	FOnlineSessionSettings* Settings = SessionInterface->GetSessionSettings(NAME_GameSession);
	if (Settings == nullptr) { return; }

	//스팀이 한글을 ANSI로 읽어서 깨지므로 Base64로 보냄
	Settings->Set(YKRoomNameKey, FBase64::Encode(CurrentRoomName, EBase64Mode::UrlSafe), EOnlineDataAdvertisementType::ViaPingOnly);
	Settings->Set(YKPlayerCountKey, CurrentPlayerCount, EOnlineDataAdvertisementType::ViaPingOnly);
	Settings->Set(YKInGameKey, bIsInGame, EOnlineDataAdvertisementType::ViaPingOnly);
	Settings->Set(YKRoomCodeKey, CurrentRoomCode, EOnlineDataAdvertisementType::ViaPingOnly);
	Settings->Set(YKPrivateKey, bIsPrivateRoom, EOnlineDataAdvertisementType::ViaPingOnly);

	SessionInterface->UpdateSession(NAME_GameSession, *Settings, true);
	UE_LOG(LogTemp, Log, TEXT("[Session] 방 정보 갱신: 이름 '%s', %d명, %s"), *CurrentRoomName, CurrentPlayerCount, bIsInGame ? TEXT("게임 중") : TEXT("대기 중"));
}

void UYKSessionSubsystem::OnSessionCreated(FName SessionName, bool bWasSuccessful)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
	}

	bSessionCreated = bWasSuccessful;
	if (!bWasSuccessful)
	{
		UE_LOG(LogTemp, Error, TEXT("[Session] 스팀 방 등록에 실패했습니다."));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Session] 스팀 방 등록에 성공했습니다."));

	//등록하는 사이에 들어온 사람/이름을 반영
	PushRoomState();
}

void UYKSessionSubsystem::OnSessionsFound(bool bWasSuccessful)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
	}
	FindSessionsHandle.Reset();

	TArray<FYKRoomInfo> Rooms;
	if (bWasSuccessful && SessionSearch.IsValid())
	{
		for (int32 Index = 0; Index < SessionSearch->SearchResults.Num(); ++Index)
		{
			const FOnlineSessionSearchResult& Result = SessionSearch->SearchResults[Index];
			const FOnlineSessionSettings& Settings = Result.Session.SessionSettings;

			//우리 서버만 이 키가 있음. 없으면 같은 AppID 480을 쓰는 남의 서버
			int32 RoomPlayerCount = 0;
			if (!Settings.Get(YKPlayerCountKey, RoomPlayerCount)) { continue; }

			//0명 서버는 아직 방이 아님 (방 만들기가 차지할 빈 자리). 목록에서 참가하면 이름 없는 방이 생김
			if (RoomPlayerCount <= 0) { continue; }

			//비공개 방은 목록에 안 보임 (코드 입장 검색에서는 찾아야 해서 스팀 광고는 그대로)
			bool bRoomPrivate = false;
			Settings.Get(YKPrivateKey, bRoomPrivate);
			if (bRoomPrivate) { continue; }

			FYKRoomInfo Room;
			Room.CurrentPlayers = RoomPlayerCount;
			Room.MaxPlayers = Settings.NumPublicConnections;
			Room.PingMs = Result.PingInMs;
			Room.SearchIndex = Index;
			Settings.Get(YKInGameKey, Room.bInGame);

			FString EncodedRoomName;
			Settings.Get(YKRoomNameKey, EncodedRoomName);
			FBase64::Decode(EncodedRoomName, Room.RoomName, EBase64Mode::UrlSafe);

			Rooms.Add(Room);
		}
	}

	const int32 ResultCount = SessionSearch.IsValid() ? SessionSearch->SearchResults.Num() : 0;
	UE_LOG(LogTemp, Log, TEXT("[Session] 검색 완료: 전체 %d개 중 우리 방 %d개"), ResultCount, Rooms.Num());

	//방 만들기가 이 검색을 기다리고 있었으면 목록 방송 없이 바로 빈 서버로 접속
	//방송하면 "목록 받으면 CreateRoom" 하는 UI가 또 CreateRoom을 불러 검색이 끝없이 반복됨
	if (bCreateRoomAfterSearch)
	{
		bCreateRoomAfterSearch = false;
		TravelToEmptyRoom(bWasSuccessful);
		return;
	}

	if (bJoinByCodeAfterSearch)
	{
		bJoinByCodeAfterSearch = false;
		TravelToCodeRoom(bWasSuccessful);
		return;
	}

	OnRoomsFound.Broadcast(bWasSuccessful, Rooms);
}

void UYKSessionSubsystem::OnNetworkFailed(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	//PIE 리슨 서버 등에서 서버 쪽 드라이버 실패(클라가 나감)는 무시
	if (NetDriver != nullptr && NetDriver->GetNetMode() != NM_Client) { return; }

	switch (FailureType)
	{
	case ENetworkFailure::PendingConnectionFailure:
		//서버 PreLogin이 넣은 문장("방이 꽉 찼습니다." 등)이 그대로 옴
		ReportJoinFailure(ErrorString.IsEmpty() ? TEXT("서버에 접속하지 못했습니다.") : ErrorString);
		break;
	case ENetworkFailure::ConnectionTimeout:
		//접속 중(아직 입장 전)에는 접속용 드라이버(NAME_PendingNetDriver, PendingNetGame.cpp 45)로 옴 → 응답 없음
		if (NetDriver != nullptr && NetDriver->NetDriverName == NAME_PendingNetDriver)
		{
			ReportJoinFailure(TEXT("서버가 응답하지 않습니다."));
			break;
		}
		ReportJoinFailure(TEXT("서버와 연결이 끊어졌습니다."));
		break;
	case ENetworkFailure::ConnectionLost:
		ReportJoinFailure(TEXT("서버와 연결이 끊어졌습니다."));
		break;
	default:
		ReportJoinFailure(TEXT("서버에 접속하지 못했습니다."));
		break;
	}
}

void UYKSessionSubsystem::OnTravelFailed(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	ReportJoinFailure(TEXT("서버에 접속하지 못했습니다."));
}

void UYKSessionSubsystem::ReportJoinFailure(const FString& Reason)
{
	//거절 한 번에 네트워크 실패와 이동 실패가 같이 올 수 있음. 먼저 온 진짜 이유를 남김
	if (!PendingJoinFailureReason.IsEmpty()) { return; }

	UE_LOG(LogTemp, Warning, TEXT("[Session] 입장 실패/끊김: %s"), *Reason);
	PendingJoinFailureReason = Reason;
	OnJoinRoomFailed.Broadcast(Reason);
}
