#include "Core/YKLobbyGameMode.h"
#include "Characters/YKPlayerController.h"
#include "Core/YKPlayerState.h"
#include "GameFramework/GameStateBase.h"

AYKLobbyGameMode::AYKLobbyGameMode()
{
	//로비는 인게임과 같은 공용 컨트롤러
	PlayerControllerClass = AYKPlayerController::StaticClass();

	PlayerStateClass = AYKPlayerState::StaticClass();

	//PlayerState 값(팀)을 CopyProperties로 넘길 수 있음
	bUseSeamlessTravel = true;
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

	//한 명이라도 준비 안 했으면 시작 안 함
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* YoinkPlayerState = Cast<AYKPlayerState>(PlayerState);

		//방장은 준비 대신 시작 버튼을 누르므로 확인에서 뺌
		if (YoinkPlayerState != nullptr && YoinkPlayerState->IsLeader()) { continue; }

		if (YoinkPlayerState == nullptr || !YoinkPlayerState->IsReady())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Lobby] 준비 안 한 플레이어가 있습니다: %s"), *PlayerState->GetPlayerName());
			return;
		}
	}
	
	UE_LOG(LogTemp, Log, TEXT("[Lobby] 게임을 시작합니다: %s"), *MatchMapPath);
	GetWorld()->ServerTravel(MatchMapPath);
}

void AYKLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 플레이어가 접속했습니다. (%d/%d)"), *NewPlayer->PlayerState->GetPlayerName(), GetNumPlayers(), RequiredPlayerCount);

	//인원이 적은 팀으로 자동 배정. 방금 들어온 사람은 아직 팀이 None이라 세지 않음
	AYKPlayerState* JoinedPlayerState = NewPlayer->GetPlayerState<AYKPlayerState>();
	if (JoinedPlayerState != nullptr)
	{
		JoinedPlayerState->AssignTeam(GetLeastPopulatedTeam());
		UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 님이 %s 팀에 배정되었습니다."), *JoinedPlayerState->GetPlayerName(), *UEnum::GetValueAsString(JoinedPlayerState->GetTeamId()));
	}
	
	//방장이 없으면 방금 들어온 사람이 방장 (첫 입장자)
	bool bHasLeader = false;
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* YoinkPlayerState = Cast<AYKPlayerState>(PlayerState);
		if (YoinkPlayerState != nullptr && YoinkPlayerState->IsLeader())
		{
			bHasLeader = true;
			break;
		}
	}

	if (bHasLeader) { return; }

	AYKPlayerState* NewPlayerState = NewPlayer->GetPlayerState<AYKPlayerState>();
	if (NewPlayerState == nullptr) { return; }

	NewPlayerState->ChangeLeader(true);
	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 님이 방장이 되었습니다"), *NewPlayerState->GetPlayerName());
}

void AYKLobbyGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	//Logout 시점엔 나가는 사람이 아직 목록에 있어서 1을 뺌
	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 플레이어가 퇴장했습니다. (%d/%d)"), *Exiting->PlayerState->GetPlayerName(), GetNumPlayers() - 1, RequiredPlayerCount);

	//나간 사람이 방장이면 남은 사람 중 가장 먼저 들어온 사람에게 넘김
	const AYKPlayerState* ExitingPlayerState = Exiting->GetPlayerState<AYKPlayerState>();
	if (ExitingPlayerState == nullptr || !ExitingPlayerState->IsLeader()) { return; }

	//Logout 시점엔 나가는 사람이 아직 PlayerArray에 있어서 건너뜀
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		AYKPlayerState* NextLeader = Cast<AYKPlayerState>(PlayerState);
		if (NextLeader == nullptr || NextLeader == ExitingPlayerState) { continue; }

		NextLeader->ChangeLeader(true);
		UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 님이 방장이 되었습니다."), *NextLeader->GetPlayerName());
		break;
	}
	
}

EYKTeam AYKLobbyGameMode::GetLeastPopulatedTeam() const
{
	int32 Team0Count = 0;
	int32 Team1Count = 0;

	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* YoinkPlayerState = Cast<AYKPlayerState>(PlayerState);
		if (YoinkPlayerState == nullptr) { continue; }

		if (YoinkPlayerState->GetTeamId() == EYKTeam::Team0) { ++Team0Count; }
		else if (YoinkPlayerState->GetTeamId() == EYKTeam::Team1) { ++Team1Count; }
	}

	return Team0Count <= Team1Count ? EYKTeam::Team0 : EYKTeam::Team1;
}

