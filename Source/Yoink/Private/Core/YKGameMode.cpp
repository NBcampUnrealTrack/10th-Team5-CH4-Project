#include "Core/YKGameMode.h"
#include "Characters/YKPlayerController.h"
#include "Core/YKGameState.h"
#include "Core/YKPlayerState.h"
#include "Core/YKSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/ConstructorHelpers.h"


AYKGameMode::AYKGameMode()
{
	PlayerControllerClass = AYKPlayerController::StaticClass();
	GameStateClass = AYKGameState::StaticClass();
	PlayerStateClass = AYKPlayerState::StaticClass();

	//경기 끝나고 로비로 돌아갈 때 연결과 팀(PlayerState CopyProperties)을 유지
	bUseSeamlessTravel = true;

	//일단 현재 C++ 캐릭터는 메시가 없어서 메시가 들어 있는 BP 캐릭터를 기본 폰으로 씀
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnClassFinder(TEXT("/Game/AYoink/Characters/Blueprints/BP_YKPlayerCharacter"));
	if (PlayerPawnClassFinder.Succeeded())
	{
		DefaultPawnClass = PlayerPawnClassFinder.Class;
	}
}

void AYKGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) { return; }

	//로비에서 넘어온 사람은 Seamless Travel이라 여기를 안 거침. 새로 접속하는 사람만 검사
	UGameInstance* GameInstance = GetGameInstance();
	UYKSessionSubsystem* SessionSubsystem = GameInstance != nullptr ? GameInstance->GetSubsystem<UYKSessionSubsystem>() : nullptr;
	if (SessionSubsystem != nullptr) { ErrorMessage = SessionSubsystem->CheckJoinAllowed(Options); }

	if (!ErrorMessage.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Match] 입장 거절: %s"), *ErrorMessage);
	}
}

FString AYKGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	//스폰 자리는 Super 안에서 정해지므로 팀을 먼저 정함
	if (AYKPlayerState* YKPlayerState = NewPlayerController->GetPlayerState<AYKPlayerState>())
	{
		YKPlayerState->AssignTeam(GetLeastPopulatedTeamId());
	}

	return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
}

AActor* AYKGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    const AYKPlayerState* YKPlayerState = Player ? Player->GetPlayerState<AYKPlayerState>() : nullptr;
    if (YKPlayerState == nullptr || YKPlayerState->GetTeamId() == EYKTeam::None)
    {
        return Super::ChoosePlayerStart_Implementation(Player);
    }

    const FName TeamStartTag(*StaticEnum<EYKTeam>()->GetNameStringByValue(static_cast<int64>(YKPlayerState->GetTeamId())));
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        APlayerStart* PlayerStart = *It;
        if (PlayerStart->PlayerStartTag == TeamStartTag && !IsPlayerStartTaken(PlayerStart))
        {
            return PlayerStart;
        }
    }

    //팀 자리가 없거나 모자라면 엔진 기본 방식으로 고름 (엔진 기본 방식 = 아무 빈 자리 랜덤으로)
    return Super::ChoosePlayerStart_Implementation(Player);
}

EYKTeam AYKGameMode::GetLeastPopulatedTeamId() const
{
    TArray<int32> TeamPlayerCounts;
    TeamPlayerCounts.Init(0, NumTeams);

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        const AYKPlayerState* YKPlayerState = Cast<AYKPlayerState>(PlayerState);
        if (YKPlayerState == nullptr)
        {
            continue;
        }

        const int32 TeamIndex = static_cast<int32>(YKPlayerState->GetTeamId());
        if (!TeamPlayerCounts.IsValidIndex(TeamIndex))
        {
            continue;
        }

        ++TeamPlayerCounts[TeamIndex];
    }

    int32 LeastPopulatedTeamId = 0;
    for (int32 TeamId = 1; TeamId < NumTeams; ++TeamId)
    {
        if (TeamPlayerCounts[TeamId] < TeamPlayerCounts[LeastPopulatedTeamId])
        {
            LeastPopulatedTeamId = TeamId;
        }
    }
    return static_cast<EYKTeam>(LeastPopulatedTeamId);
}

bool AYKGameMode::IsPlayerStartTaken(const APlayerStart* PlayerStart) const
{
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        const AController* Controller = It->Get();
        if (Controller != nullptr && Controller->StartSpot.Get() == PlayerStart)
        {
            return true;
        }
    }

    return false;
}