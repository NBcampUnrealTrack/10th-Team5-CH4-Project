#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Engine/EngineBaseTypes.h"
#include "YKSessionSubsystem.generated.h"

//방 목록 한 줄에 보여 줄 정보
USTRUCT(BlueprintType)
struct FYKRoomInfo
{
	GENERATED_BODY()

	//true = 게임 중, false = 대기 중
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	bool bInGame = false;

	//지금 들어와 있는 인원
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 CurrentPlayers = 0;

	//최대 인원
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 MaxPlayers = 0;

	//내 PC에서 이 방 서버까지 핑(ms)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 PingMs = 0;

	//입장할 때 JoinRoom에 그대로 넘겨 주는 번호
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 SearchIndex = 0;

	//방 이름
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	FString RoomName;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRoomsFound, bool, bSuccess, const TArray<FYKRoomInfo>&, Rooms);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnJoinRoomFailed, const FString&, Reason);

//방 목록(스팀 세션) 담당. 서버는 방 등록/갱신, 클라는 검색/입장. 맵이 바뀌어도 살아 있도록 GameInstance에 붙음
UCLASS(Config = Game)
class YOINK_API UYKSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	//[클라] 마지막 입장 실패/끊김 이유를 꺼내고 비움. 없으면 빈 문자열
	//실패하면 엔진이 맵을 다시 열어서 UI가 새로 생기므로, 새 화면이 열릴 때 이걸로 팝업을 띄움
	UFUNCTION(BlueprintCallable, Category = "Session")
	FString ConsumeJoinFailureReason();

	//[클라] 방 목록 검색 시작. 끝나면 OnRoomsFound로 결과가 옴
	UFUNCTION(BlueprintCallable, Category = "Session")
	void FindRooms();

	//[클라] 목록에서 고른 방에 입장. 성공하면 로비 맵으로 넘어가고, 실패하면 OnJoinRoomFailed
	UFUNCTION(BlueprintCallable, Category = "Session")
	void JoinRoom(int32 SearchIndex);

	//[클라] 빈 서버에 들어가서 방 이름을 정함. 스스로 최신 목록을 검색한 뒤 빈 서버를 고름. 실패하면 OnJoinRoomFailed
	//bIsPrivate = true면 목록에 안 보이고 방 코드로만 들어올 수 있음. 코드는 서버가 자동으로 만듦
	UFUNCTION(BlueprintCallable, Category = "Session")
	void CreateRoom(const FString& RoomName, bool bIsPrivate = false);

	//[클라] 방 코드(4자리)로 입장. 공개/비공개 방 모두 가능. 실패하면 OnJoinRoomFailed
	UFUNCTION(BlueprintCallable, Category = "Session")
	void JoinRoomByCode(const FString& RoomCode);

	//[클라] "입장 중" 모달의 취소. 서버 응답을 기다리는 접속 시도를 끊고 지금 화면(타이틀)에 남음
	UFUNCTION(BlueprintCallable, Category = "Session")
	void CancelJoinRoom();

	//[클라] 대기실에서 방 나가기. 서버 연결을 끊고 타이틀 맵으로 감
	UFUNCTION(BlueprintCallable, Category = "Session")
	void LeaveRoom();

	//[서버] 로비 맵이 시작될 때. 처음이면 스팀에 방 등록, 이미 등록돼 있으면 "대기 중"으로 되돌림
	void RegisterServer(int32 MaxPlayers);

	//[서버] 방 만들기로 들어온 사람이 보낸 방 이름(Base64)과 비공개 여부로 방을 차지하고 방 코드를 만듦. 이미 주인이 있으면 무시
	void ClaimRoom(const FString& EncodedRoomName, bool bIsPrivate);

	//[서버] 인원이 바뀔 때. 0명이 되면 방 이름을 비워서 다시 빈 서버가 됨
	void NotifyPlayerCountChanged(int32 NewPlayerCount);

	//[서버] 게임 맵으로 넘어갈 때. 목록에 "게임 중"으로 보임
	void NotifyMatchStarted();

	//[서버] 접속 검문. 들어오면 안 되면 이유 문장, 괜찮으면 빈 문자열
	FString CheckJoinAllowed(const FString& Options) const;

	//[서버] 지금 방 이름. 클라에서는 항상 비어 있음 → 클라 UI는 AYKLobbyGameState의 RoomName을 읽음
	const FString& GetCurrentRoomName() const { return CurrentRoomName; }

	//[서버] 지금 방 코드(4자리). 클라에서는 항상 비어 있음 → 클라 UI는 AYKLobbyGameState의 RoomCode를 읽음
	const FString& GetCurrentRoomCode() const { return CurrentRoomCode; }

	//[서버] 지금 방이 비공개면 true
	bool IsPrivateRoom() const { return bIsPrivateRoom; }

	//FindRooms가 끝나면 방송
	UPROPERTY(BlueprintAssignable, Category = "Session")
	FOnRoomsFound OnRoomsFound;

	//입장 실패하면 방송
	UPROPERTY(BlueprintAssignable, Category = "Session")
	FOnJoinRoomFailed OnJoinRoomFailed;

private:
	//지금 켜진 온라인 서비스(스팀/Null)의 세션 기능
	IOnlineSessionPtr GetSessionInterface() const;

	//검색 결과 SearchIndex번 서버로 접속. TravelOptions는 주소 뒤에 붙는 ?옵션
	void TravelToRoom(int32 SearchIndex, const FString& TravelOptions);

	//[클라] 스팀 세션에 참가한 뒤 서버로 접속. 클라에 세션이 있어야 엔진 보이스가 돌아감 (VoiceInterfaceImpl.cpp 117)
	void JoinSessionAndTravel(const FOnlineSessionSearchResult& Result, const FString& TravelOptions);

	//기다리던 방 세션에 참가 신청
	void JoinPendingSession();

	//전에 들어갔던 방 세션을 다 지웠을 때 (스팀은 비동기로 지움)
	void OnOldSessionDestroyed(FName SessionName, bool bWasSuccessful);

	//방 세션 참가가 끝났을 때 엔진이 부름
	void OnSessionJoined(FName SessionName, EOnJoinSessionCompleteResult::Type JoinResult);

	//주소("IP:포트?옵션")로 접속
	void TravelToAddress(const FString& Address);

	//방 이름/인원/게임 중을 스팀에 다시 보냄
	void PushRoomState();

	//방 만들기용 검색이 끝나면 부름. 빈 서버(0명, 대기 중) 중 첫 번째로 접속
	void TravelToEmptyRoom(bool bSearchSucceeded);

	//코드 입장용 검색이 끝나면 부름. 코드가 같은 방으로 접속
	void TravelToCodeRoom(bool bSearchSucceeded);

	//스팀 등록이 끝났을 때 엔진이 부름
	void OnSessionCreated(FName SessionName, bool bWasSuccessful);

	//스팀 검색이 끝났을 때 엔진이 부름
	void OnSessionsFound(bool bWasSuccessful);

	//접속 중 거절, 연결 끊김, 응답 없음일 때 엔진이 부름 (서버 PreLogin 거절 이유가 ErrorString으로 옴)
	void OnNetworkFailed(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);

	//서버로 이동(접속 시작) 자체가 실패했을 때 엔진이 부름
	void OnTravelFailed(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	//실패 이유를 저장하고 UI에 방송. 한 번 실패에 두 이벤트가 같이 올 수 있어서 첫 번째만 씀
	void ReportJoinFailure(const FString& Reason);

	//이 IP의 서버만 검색 (EC2 공인 IP). 비우면 거르지 않음. DefaultGame.ini에서 설정
	UPROPERTY(Config)
	FString ServerIpFilter;

	bool bIsInGame = false;
	bool bSessionCreated = false;
	int32 CurrentPlayerCount = 0;
	int32 MaxRoomPlayers = 0;
	FString CurrentRoomName;

	//[서버] 지금 방 코드와 비공개 여부. 다 나가면 비움
	FString CurrentRoomCode;
	bool bIsPrivateRoom = false;
	FDelegateHandle CreateSessionHandle;
	FDelegateHandle FindSessionsHandle;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
	FDelegateHandle JoinSessionHandle;

	//[클라] 세션 참가를 기다리는 방과 접속 옵션. 취소하면 bJoinSessionPending = false
	FOnlineSessionSearchResult PendingJoinResult;
	FString PendingTravelOptions;
	bool bJoinSessionPending = false;

	//아직 UI가 꺼내 가지 않은 실패 이유
	FString PendingJoinFailureReason;

	//방 만들기를 눌렀고 검색 결과를 기다리는 중이면 true. 그때 쓸 방 이름
	bool bCreateRoomAfterSearch = false;
	FString PendingCreateRoomName;
	bool bPendingCreatePrivate = false;

	//방 코드 입장을 눌렀고 검색 결과를 기다리는 중이면 true. 그때 찾을 코드
	bool bJoinByCodeAfterSearch = false;
	FString PendingJoinRoomCode;
	TSharedPtr<FOnlineSessionSearch> SessionSearch;
};
