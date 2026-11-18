#include "Core/YKLobbyGameState.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerState.h"

void AYKLobbyGameState::BroadcastChatMessage(const APlayerState* Sender, const FString& Message)
{
	if (!HasAuthority() || Sender == nullptr) { return; }

	//클라가 보낸 값이라 서버에서 다시 자름
	const FString TrimmedMessage = Message.TrimStartAndEnd().Left(MaxChatMessageLength);
	if (TrimmedMessage.IsEmpty()) { return; }

	//보낸 사람 이름은 클라가 주는 게 아니라 서버의 PlayerState에서 (남의 이름으로 못 보냄)
	UE_LOG(LogTemp, Log, TEXT("[Chat] %s: %s"), *Sender->GetPlayerName(), *TrimmedMessage);
	MC_ReceiveChatMessage(Sender->GetPlayerName(), TrimmedMessage);
}

void AYKLobbyGameState::MC_ReceiveChatMessage_Implementation(const FString& SenderName, const FString& Message)
{
	OnChatMessageReceived.Broadcast(SenderName, Message);
}

void AYKLobbyGameState::ChangeRoomInfo(const FString& NewRoomName, const FString& NewRoomCode, bool bNewPrivate)
{
	if (!HasAuthority()) { return; }

	RoomName = NewRoomName;
	RoomCode = NewRoomCode;
	bIsPrivateRoom = bNewPrivate;
}

void AYKLobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AYKLobbyGameState, RoomName);
	DOREPLIFETIME(AYKLobbyGameState, RoomCode);
	DOREPLIFETIME(AYKLobbyGameState, bIsPrivateRoom);
}
