#include "Core/YKSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "Misc/Base64.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

//세션 설정 키. 스팀으로 보낼 때 "이름_타입"이 되므로 이름에 _를 쓰면 안 됨
static const FName YKRoomNameKey(TEXT("YKROOMNAME"));
static const FName YKPlayerCountKey(TEXT("YKPLAYERS"));
static const FName YKInGameKey(TEXT("YKINGAME"));

//스팀 플러그인의 IP 필터 키 이름 (엔진 private 헤더 SEARCH_STEAM_HOSTIP와 같은 글자)
static const FName YKSteamHostIpKey(TEXT("SteamHostIp"));

//방 이름 최대 글자 수
static const int32 YKMaxRoomNameLength = 20;

void UYKSessionSubsystem::FindRooms()
{
	//검색 중에 또 누르면 엔진이 무시하고 결과도 안 줌. 진행 중이면 기다림
	if (FindSessionsHandle.IsValid()) { return; }

	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		OnRoomsFound.Broadcast(false, TArray<FYKRoomInfo>());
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
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
		FindSessionsHandle.Reset();
		OnRoomsFound.Broadcast(false, TArray<FYKRoomInfo>());
	}
}

void UYKSessionSubsystem::JoinRoom(int32 SearchIndex)
{
	TravelToRoom(SearchIndex, FString());
}

void UYKSessionSubsystem::CreateRoom(const FString& RoomName)
{
	if (!SessionSearch.IsValid())
	{
		OnJoinRoomFailed.Broadcast(TEXT("먼저 방 목록을 불러와 주세요."));
		return;
	}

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
			TravelToRoom(Index, FString::Printf(TEXT("?RoomName=%s"), *EncodedRoomName));
			return;
		}
	}

	OnJoinRoomFailed.Broadcast(TEXT("빈 방이 없습니다. 잠시 후 다시 시도해 주세요."));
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

	CreateSessionHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnSessionCreated));

	UE_LOG(LogTemp, Log, TEXT("[Session] 스팀에 방 등록을 시작합니다. 최대 %d명"), MaxPlayers);
	SessionInterface->CreateSession(0, NAME_GameSession, Settings);
}

void UYKSessionSubsystem::ClaimRoomName(const FString& EncodedRoomName)
{
	if (!CurrentRoomName.IsEmpty() || EncodedRoomName.IsEmpty()) { return; }

	FString DecodedRoomName;
	if (!FBase64::Decode(EncodedRoomName, DecodedRoomName, EBase64Mode::UrlSafe))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Session] 방 이름을 읽지 못했습니다: %s"), *EncodedRoomName);
		return;
	}

	CurrentRoomName = DecodedRoomName.Left(YKMaxRoomNameLength);
	UE_LOG(LogTemp, Log, TEXT("[Session] 방 이름이 정해졌습니다: %s"), *CurrentRoomName);
}

void UYKSessionSubsystem::NotifyPlayerCountChanged(int32 NewPlayerCount)
{
	CurrentPlayerCount = NewPlayerCount;

	//다 나가면 빈 서버로 돌아가서 다음 사람이 "방 만들기"로 차지할 수 있음
	if (CurrentPlayerCount <= 0)
	{
		CurrentRoomName.Empty();
	}

	PushRoomState();
}

void UYKSessionSubsystem::NotifyMatchStarted()
{
	bIsInGame = true;
	PushRoomState();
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

	//JoinSession 없이 검색 결과에서 바로 "IP:포트"를 꺼냄
	FString Address;
	if (!SessionInterface->GetResolvedConnectString(Result, NAME_GamePort, Address))
	{
		OnJoinRoomFailed.Broadcast(TEXT("방 주소를 찾지 못했습니다."));
		return;
	}

	APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
	if (PlayerController == nullptr)
	{
		OnJoinRoomFailed.Broadcast(TEXT("플레이어를 찾지 못했습니다."));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Session] %s 서버로 접속합니다."), *Address);
	PlayerController->ClientTravel(Address + TravelOptions, TRAVEL_Absolute);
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
	OnRoomsFound.Broadcast(bWasSuccessful, Rooms);
}
