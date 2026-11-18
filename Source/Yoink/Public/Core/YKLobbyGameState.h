#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "YKLobbyGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLobbyChatReceived, const FString&, SenderName, const FString&, Message);

//로비 맵에서 모든 클라가 보는 방 정보. 서버(로비 GameMode)가 정하고 클라는 읽기만 함
UCLASS()
class YOINK_API AYKLobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	//방 이름/코드/비공개 여부 바꾸기. 서버에서만 동작 (로비 GameMode가 부름)
	void ChangeRoomInfo(const FString& NewRoomName, const FString& NewRoomCode, bool bNewPrivate);

	//로비 화면에 띄울 방 이름. 아직 복제가 안 왔으면 빈 문자열
	const FString& GetRoomName() const { return RoomName; }

	//로비 화면에 띄울 방 코드(4자리, 복사 버튼용). 아직 복제가 안 왔으면 빈 문자열
	const FString& GetRoomCode() const { return RoomCode; }

	//비공개 방이면 true (코드로만 입장 가능)
	bool IsPrivateRoom() const { return bIsPrivateRoom; }

	//[서버] 채팅 한 줄을 로비 모두에게 보냄. 앞뒤 공백을 자르고 길이를 제한, 빈 줄은 무시
	void BroadcastChatMessage(const APlayerState* Sender, const FString& Message);

	//채팅 한 줄이 도착하면 방송 (모든 클라). UI 채팅창이 여기에 붙음
	UPROPERTY(BlueprintAssignable, Category = "Lobby")
	FOnLobbyChatReceived OnChatMessageReceived;

	//채팅 한 줄 최대 글자 수. UI 입력칸 제한도 이 값으로
	static constexpr int32 MaxChatMessageLength = 100;

private:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//서버가 부르면 모든 클라에서 실행됨 → OnChatMessageReceived 방송
	UFUNCTION(NetMulticast, Reliable)
	void MC_ReceiveChatMessage(const FString& SenderName, const FString& Message);

	//방 이름. 서버만 바꾸고 모든 클라에 복제
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
	FString RoomName;

	//방 코드(4자리). 공개/비공개 모두 있음
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
	FString RoomCode;

	//비공개 방 여부
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
	bool bIsPrivateRoom = false;
};
