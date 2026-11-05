#include "Core/YKLobbyGameMode.h"
#include "Characters/YKPlayerController.h"
#include "GameFramework/PlayerState.h"

AYKLobbyGameMode::AYKLobbyGameMode()
{
	//로비는 인게임과 같은 공용 컨트롤러
	PlayerControllerClass = AYKPlayerController::StaticClass();
}

void AYKLobbyGameMode::TravelToMatch()
{
	if (!HasAuthority()) { return; }

	const int32 PlayerCount = GetNumPlayers();
	if (PlayerCount < RequiredPlayerCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Lobby] 게임을 진행하기 위한 최소 인원이 부족합니다: %d/%d"), PlayerCount, RequiredPlayerCount);
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Lobby] 게임을 시작합니다: %s"), *MatchMapPath);
	GetWorld()->ServerTravel(MatchMapPath);
}

void AYKLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 플레이어가 접속했습니다. (%d/%d)"), *NewPlayer->PlayerState->GetPlayerName(), GetNumPlayers(), RequiredPlayerCount);
}

void AYKLobbyGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	//Logout 시점엔 나가는 사람이 아직 목록에 있어서 1을 뺌
	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 플레이어가 퇴장했습니다. (%d/%d)"), *Exiting->PlayerState->GetPlayerName(), GetNumPlayers() - 1, RequiredPlayerCount);
}