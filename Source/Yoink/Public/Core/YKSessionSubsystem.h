#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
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
	//[클라] 방 목록 검색 시작. 끝나면 OnRoomsFound로 결과가 옴
	UFUNCTION(BlueprintCallable, Category = "Session")
	void FindRooms();

	//[클라] 목록에서 고른 방에 입장. 성공하면 로비 맵으로 넘어가고, 실패하면 OnJoinRoomFailed
	UFUNCTION(BlueprintCallable, Category = "Session")
	void JoinRoom(int32 SearchIndex);

	//[클라] 빈 서버에 들어가서 방 이름을 정함. FindRooms를 먼저 한 번 해야 함
	UFUNCTION(BlueprintCallable, Category = "Session")
	void CreateRoom(const FString& RoomName);

	//[서버] 로비 맵이 시작될 때. 처음이면 스팀에 방 등록, 이미 등록돼 있으면 "대기 중"으로 되돌림
	void RegisterServer(int32 MaxPlayers);

	//[서버] 들어온 사람이 보낸 방 이름(Base64). 이미 이름이 있으면 무시
	void ClaimRoomName(const FString& EncodedRoomName);

	//[서버] 인원이 바뀔 때. 0명이 되면 방 이름을 비워서 다시 빈 서버가 됨
	void NotifyPlayerCountChanged(int32 NewPlayerCount);

	//[서버] 게임 맵으로 넘어갈 때. 목록에 "게임 중"으로 보임
	void NotifyMatchStarted();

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

	//방 이름/인원/게임 중을 스팀에 다시 보냄
	void PushRoomState();

	//스팀 등록이 끝났을 때 엔진이 부름
	void OnSessionCreated(FName SessionName, bool bWasSuccessful);

	//스팀 검색이 끝났을 때 엔진이 부름
	void OnSessionsFound(bool bWasSuccessful);

	//이 IP의 서버만 검색 (EC2 공인 IP). 비우면 거르지 않음. DefaultGame.ini에서 설정
	UPROPERTY(Config)
	FString ServerIpFilter;

	bool bIsInGame = false;
	bool bSessionCreated = false;
	int32 CurrentPlayerCount = 0;
	FString CurrentRoomName;
	FDelegateHandle CreateSessionHandle;
	FDelegateHandle FindSessionsHandle;
	TSharedPtr<FOnlineSessionSearch> SessionSearch;
};
