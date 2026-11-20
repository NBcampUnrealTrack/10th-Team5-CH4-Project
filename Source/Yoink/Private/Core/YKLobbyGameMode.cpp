#include "Core/YKLobbyGameMode.h"
#include "Characters/YKPlayerController.h"
#include "Core/YKPlayerState.h"
#include "Core/YKLobbyGameState.h"
#include "Core/YKSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Characters/YKPlayerCharacter.h"

AYKLobbyGameMode::AYKLobbyGameMode()
{
	//로비는 인게임과 같은 공용 컨트롤러
	PlayerControllerClass = AYKPlayerController::StaticClass();

	PlayerStateClass = AYKPlayerState::StaticClass();

	//방 이름처럼 로비 화면에 보여 줄 정보를 클라에 복제
	GameStateClass = AYKLobbyGameState::StaticClass();

	//PlayerState 값(팀)을 CopyProperties로 넘길 수 있음
	bUseSeamlessTravel = true;

	//로비에서도 경기와 같은 캐릭터로 돌아다님. 지정이 없으면 엔진 기본 폰(공)이 나옴 (YKGameMode.cpp와 같은 BP)
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnClassFinder(TEXT("/Game/AYoink/Characters/Blueprints/BP_YKPlayerCharacter"));
	if (PlayerPawnClassFinder.Succeeded())
	{
		DefaultPawnClass = PlayerPawnClassFinder.Class;
	}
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

	int32 Team0Count = 0;
	int32 Team1Count = 0;

	//한 명이라도 준비 안 했으면 시작 안 함
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* YoinkPlayerState = Cast<AYKPlayerState>(PlayerState);

		//팀 인원 세기. 방장도 팀원이라 아래 방장 건너뛰기보다 먼저 설계
		if (YoinkPlayerState != nullptr && YoinkPlayerState->GetTeamId() == EYKTeam::Team0) { ++Team0Count; }
		else if (YoinkPlayerState != nullptr && YoinkPlayerState->GetTeamId() == EYKTeam::Team1) { ++Team1Count; }
		
		//방장은 준비 대신 시작 버튼을 누르므로 확인에서 뺌
		if (YoinkPlayerState != nullptr && YoinkPlayerState->IsLeader()) { continue; }

		if (YoinkPlayerState == nullptr || !YoinkPlayerState->IsReady())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Lobby] 준비 안 한 플레이어가 있습니다: %s"), *PlayerState->GetPlayerName());
			return;
		}
	}

	//정확히3대3 이어야 시작. 펀치로 팀을 바꿔 4대2가 될 수 있어서 확인
	const int32 PlayersPerTeam = RequiredPlayerCount / 2;
	if (Team0Count != PlayersPerTeam || Team1Count != PlayersPerTeam)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Lobby] 팀 인원이 맞지 않습니다. 팀0 %d명, 팀1 %d명 (팀당 %d명 필요)"), Team0Count, Team1Count, PlayersPerTeam);
		return;
	}
	
	UE_LOG(LogTemp, Log, TEXT("[Lobby] 게임을 시작합니다: %s"), *MatchMapPath);
	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { SessionSubsystem->NotifyMatchStarted(); }

	GetWorld()->ServerTravel(MatchMapPath);
}

void AYKLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 플레이어가 접속했습니다. (%d/%d)"), *NewPlayer->PlayerState->GetPlayerName(), GetNumPlayers(), RequiredPlayerCount);

	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { SessionSubsystem->NotifyPlayerCountChanged(GetNumPlayers()); }

	//인원이 적은 팀으로 자동 배정. 방금 들어온 사람은 아직 팀이 None이라 세지 않음
	AYKPlayerState* JoinedPlayerState = NewPlayer->GetPlayerState<AYKPlayerState>();
	if (JoinedPlayerState != nullptr)
	{
		JoinedPlayerState->AssignTeam(GetLeastPopulatedTeam());
		UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 님이 %s 팀에 배정되었습니다."), *JoinedPlayerState->GetPlayerName(), *UEnum::GetValueAsString(JoinedPlayerState->GetTeamId()));

		//누리 서버: 캐릭터는 Super::PostLogin 안에서 팀이 정해지기 전에 빙의됨 (GameModeBase.cpp 1041, 1080). 그래서 팀을 정한 뒤 옷 색을 다시 입힘
		if (AYKPlayerCharacter* JoinedCharacter = NewPlayer->GetPawn<AYKPlayerCharacter>())
		{
			JoinedCharacter->RefreshTeamAppearance();
		}
	}
	
	AssignLeaderIfMissing(NewPlayer);
}

void AYKLobbyGameMode::HandleSeamlessTravelPlayer(AController*& TravelingController)
{
	Super::HandleSeamlessTravelPlayer(TravelingController);

	//경기 끝나고 돌아온 사람은 PostLogin을 안 거침 (GameModeBase.cpp 598~633). 팀은 CopyProperties로 이미 있음
	//방장/준비는 안 넘어와서 인원 알림과 방장 지정만 여기서 다시 함
	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { SessionSubsystem->NotifyPlayerCountChanged(GetNumPlayers()); }

	AssignLeaderIfMissing(Cast<APlayerController>(TravelingController));
}

void AYKLobbyGameMode::AssignLeaderIfMissing(APlayerController* NewPlayer)
{
	if (NewPlayer == nullptr) { return; }

	//방장이 없으면 방금 들어온 사람이 방장 (첫 입장자, 경기 후엔 먼저 돌아온 사람)
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* YoinkPlayerState = Cast<AYKPlayerState>(PlayerState);
		if (YoinkPlayerState != nullptr && YoinkPlayerState->IsLeader()) { return; }
	}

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

	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { SessionSubsystem->NotifyPlayerCountChanged(GetNumPlayers() - 1); }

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

void AYKLobbyGameMode::ChangePlayerTeam(APlayerController* PlayerController, EYKTeam NewTeam)
{
	AYKPlayerState* YoinkPlayerState = PlayerController != nullptr ? PlayerController->GetPlayerState<AYKPlayerState>() : nullptr;
	if (YoinkPlayerState == nullptr || NewTeam == EYKTeam::None || YoinkPlayerState->GetTeamId() == NewTeam) { return; }

	//바꿀 팀이 이미 팀당 정원이면 안 바꿈. 시작 조건(정확히 3대3)과 같은 기준
	int32 NewTeamCount = 0;
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		const AYKPlayerState* OtherPlayerState = Cast<AYKPlayerState>(PlayerState);
		if (OtherPlayerState != nullptr && OtherPlayerState->GetTeamId() == NewTeam) { ++NewTeamCount; }
	}

	const int32 PlayersPerTeam = RequiredPlayerCount / 2;
	if (NewTeamCount >= PlayersPerTeam)
	{
		UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 팀이 가득 차서 %s 님의 팀을 바꾸지 않습니다. (%d/%d)"), *UEnum::GetValueAsString(NewTeam), *YoinkPlayerState->GetPlayerName(), NewTeamCount, PlayersPerTeam);
		return;
	}

	YoinkPlayerState->AssignTeam(NewTeam);

	//옷 색은 캐릭터의 복제 변수로 다른 사람 화면에도 바뀜
	if (AYKPlayerCharacter* PlayerCharacter = PlayerController->GetPawn<AYKPlayerCharacter>())
	{
		PlayerCharacter->RefreshTeamAppearance();
	}

	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 님이 %s 팀으로 바꿨습니다."), *YoinkPlayerState->GetPlayerName(), *UEnum::GetValueAsString(NewTeam));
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

void AYKLobbyGameMode::BeginPlay()
{
	Super::BeginPlay();

	//경기 끝나고 돌아오면 GameState가 새로 생겨서 방 정보가 비어 있음. 서브시스템에 남은 정보를 다시 넣음
	ShareRoomInfo();

	//데디 서버만 스팀 방 목록에 등록 (PIE, 리슨 서버는 등록 안 함)
	if (!IsRunningDedicatedServer()) { return; }

	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { SessionSubsystem->RegisterServer(RequiredPlayerCount); }
}

FString AYKLobbyGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString ErrorMessage = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);

	//"방 만들기"로 들어온 사람은 접속 주소에 ?RoomName=이 붙어 있고, 비공개면 ?Private도 붙음
	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr)
	{
		SessionSubsystem->ClaimRoom(UGameplayStatics::ParseOption(Options, TEXT("RoomName")), UGameplayStatics::HasOption(Options, TEXT("Private")));
	}

	//새 방이면 새 정보, 다 나갔다 다시 찬 방이면 빈 정보로 갱신
	ShareRoomInfo();

	return ErrorMessage;
}

void AYKLobbyGameMode::ShareRoomInfo()
{
	AYKLobbyGameState* LobbyGameState = GetGameState<AYKLobbyGameState>();
	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (LobbyGameState == nullptr || SessionSubsystem == nullptr) { return; }

	LobbyGameState->ChangeRoomInfo(SessionSubsystem->GetCurrentRoomName(), SessionSubsystem->GetCurrentRoomCode(), SessionSubsystem->IsPrivateRoom());
}

UYKSessionSubsystem* AYKLobbyGameMode::GetSessionSubsystem() const
{
	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance == nullptr) { return nullptr; }

	return GameInstance->GetSubsystem<UYKSessionSubsystem>();
}

void AYKLobbyGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

	//엔진 기본 검사에서 이미 거절됐으면 그대로 둠
	if (!ErrorMessage.IsEmpty()) { return; }

	//인원, 게임 중, 방 이름은 서브시스템이 알고 있어서 판정을 맡김
	UYKSessionSubsystem* SessionSubsystem = GetSessionSubsystem();
	if (SessionSubsystem != nullptr) { ErrorMessage = SessionSubsystem->CheckJoinAllowed(Options); }

	if (!ErrorMessage.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Lobby] 입장 거절: %s"), *ErrorMessage);
	}
}

