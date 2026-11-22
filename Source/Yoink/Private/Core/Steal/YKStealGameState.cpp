// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/Steal/YKStealGameState.h"
#include "Net/UnrealNetwork.h"
#include "Core/YKDataTables.h"
#include "GameFramework/PlayerState.h"
#include "Characters/YKPlayerController.h"

AYKStealGameState::AYKStealGameState()
{
    CurrentPhase = EYKPhase::NotStarted;

    PhaseEndServerTime = 0.0f;

    // Team 0, Team 1 각 점수가 0에서 배열을 생성 및 초기화
    PublicScores.Init(0, 2);

    RemainingHighValueItemCount = 0;

    MatchResult = EYKMatchResult::Undecided;

    // 게임 입력 잠금 초기화
    bGameplayInputLocked = false;
    
    PhaseDuration = 0.0f;
}


// Getter

EYKPhase AYKStealGameState::GetCurrentPhase() const
{
    return CurrentPhase;
}


float AYKStealGameState::GetPhaseEndServerTime() const
{
    return PhaseEndServerTime;
}


const TArray<int32>& AYKStealGameState::GetPublicScores() const
{
    return PublicScores;
}


int32 AYKStealGameState::GetRemainingHighValueItemCount() const
{
    return RemainingHighValueItemCount;
}

EYKMatchResult AYKStealGameState::GetMatchResult() const
{
    return MatchResult;
}


// Setter

void AYKStealGameState::SetPhaseState(
    EYKPhase NewPhase,
    float EndServerTime,
    float Duration)
{
    if (!HasAuthority())
    {
        return;
    }

    const bool bPhaseChanged = CurrentPhase != NewPhase;

    CurrentPhase = NewPhase;
    PhaseEndServerTime = EndServerTime;
    PhaseDuration = FMath::Max(0.0f, Duration);

    if (bPhaseChanged)
    {
        OnPhaseChanged.Broadcast();
    }

    ForceNetUpdate();
}


void AYKStealGameState::SetPublicScores(
    const TArray<int32>& NewScores)
{
    if (!HasAuthority())
    {
        return;
    }

    if (NewScores.Num() != 2)
    {
        return;
    }

    PublicScores = NewScores;

    // 서버에서도 점수 변경 이벤트 발생
    OnPublicScoresChanged.Broadcast();
}


void AYKStealGameState::SetRemainingHighValueItemCount(int32 NewCount)
{
    if (!HasAuthority())
    {
        return;
    }

    RemainingHighValueItemCount = FMath::Max(0, NewCount);
}

void AYKStealGameState::SetMatchResult(EYKMatchResult NewResult)
{
    if (!HasAuthority())
    {
        return;
    }

    MatchResult = NewResult;
}

void AYKStealGameState::OnRep_PhaseEndServerTime()
{
    UE_LOG(
        LogTemp,
        Log,
        TEXT("Phase End Server Time Changed: %f"),
        PhaseEndServerTime
    );
}

void AYKStealGameState::OnRep_PublicScores()
{
    // 클라이언트의 점수 변경 이벤트 발생
    OnPublicScoresChanged.Broadcast();

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Public Scores Updated - Team0: %d, Team1: %d"),
        PublicScores.IsValidIndex(0) ? PublicScores[0] : 0,
        PublicScores.IsValidIndex(1) ? PublicScores[1] : 0
    );
}

float AYKStealGameState::GetRemainingPhaseTime() const
{
    if (CurrentPhase == EYKPhase::NotStarted ||
        CurrentPhase == EYKPhase::Finished)
    {
        return 0.0f;
    }

    const float CurrentServerTime = GetServerWorldTimeSeconds();

    return FMath::Max(
        0.0f,
        PhaseEndServerTime - CurrentServerTime
    );
}



// Replication

void AYKStealGameState::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AYKStealGameState, CurrentPhase);

    DOREPLIFETIME(AYKStealGameState, PhaseEndServerTime);

    DOREPLIFETIME(AYKStealGameState, PublicScores);

    DOREPLIFETIME(AYKStealGameState, RemainingHighValueItemCount);

    DOREPLIFETIME(AYKStealGameState, MatchResult);

    DOREPLIFETIME(AYKStealGameState, bGameplayInputLocked);

    DOREPLIFETIME(AYKStealGameState, PhaseDuration);

    DOREPLIFETIME(AYKStealGameState, PhaseResults);

    DOREPLIFETIME(AYKStealGameState, PlayerStatistics);
}

void AYKStealGameState::OnRep_CurrentPhase()
{
    OnPhaseChanged.Broadcast();

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Current Phase Changed: %d"),
        static_cast<int32>(CurrentPhase)
    );
}

bool AYKStealGameState::IsGameplayInputLocked() const
{
    return bGameplayInputLocked;
}


void AYKStealGameState::SetGameplayInputLocked(bool bLocked)
{
    // 서버에서만 변경 가능
    if (!HasAuthority())
    {
        return;
    }

    // 기존 상태와 같으면 실행하지 않음
    if (bGameplayInputLocked == bLocked)
    {
        return;
    }

    // 입력 잠금 상태 변경
    bGameplayInputLocked = bLocked;

    // 서버에서 이벤트 발생
    OnGameplayInputLockChanged.Broadcast();

    // 네트워크 갱신 요청
    ForceNetUpdate();
}

void AYKStealGameState::OnRep_GameplayInputLocked()
{
    OnGameplayInputLockChanged.Broadcast();
}

float AYKStealGameState::GetPhaseDuration() const
{
    return PhaseDuration;
}

// ---------------------------------------------------------------
// 경기 결과 관리
// ---------------------------------------------------------------

void AYKStealGameState::RecordPhaseResult(
    EYKPhase Phase,
    EYKTeam WinnerTeam)
{
    if (!HasAuthority())
    {
        return;
    }

    if (Phase == EYKPhase::NotStarted ||
        Phase == EYKPhase::Finished)
    {
        return;
    }

    FPhaseResult NewResult;

    NewResult.Phase = Phase;
    NewResult.Team0Score = PublicScores[0];
    NewResult.Team1Score = PublicScores[1];
    NewResult.WinnerTeam = WinnerTeam;

    PhaseResults.Add(NewResult);

    ForceNetUpdate();
}


void AYKStealGameState::AddPlayerStolenValue(
    APlayerState* Player,
    int32 Value)
{
    if (!HasAuthority() || !IsValid(Player) || Value <= 0)
    {
        return;
    }

    const FString PlayerID =
        FString::FromInt(Player->GetPlayerId());

    FPlayerStatistics* Statistics = PlayerStatistics.FindByPredicate(
        [&PlayerID](const FPlayerStatistics& Entry)
        {
            return Entry.PlayerID == PlayerID;
        });

    if (Statistics)
    {
        Statistics->StolenValue += Value;
    }
    else
    {
        FPlayerStatistics NewStatistics;

        NewStatistics.PlayerID = PlayerID;
        NewStatistics.PlayerName = Player->GetPlayerName();
        NewStatistics.StolenValue = Value;

        PlayerStatistics.Add(NewStatistics);
    }

    ForceNetUpdate();
}


void AYKStealGameState::AddPlayerStatusEffect(
    APlayerState* Player)
{
    if (!HasAuthority() || !IsValid(Player))
    {
        return;
    }

    const FString PlayerID =
        FString::FromInt(Player->GetPlayerId());

    FPlayerStatistics* Statistics = PlayerStatistics.FindByPredicate(
        [&PlayerID](const FPlayerStatistics& Entry)
        {
            return Entry.PlayerID == PlayerID;
        });

    if (Statistics)
    {
        Statistics->StatusEffectCount++;
    }
    else
    {
        FPlayerStatistics NewStatistics;

        NewStatistics.PlayerID = PlayerID;
        NewStatistics.PlayerName = Player->GetPlayerName();
        NewStatistics.StatusEffectCount = 1;

        PlayerStatistics.Add(NewStatistics);
    }

    ForceNetUpdate();
}


const TArray<FPhaseResult>& AYKStealGameState::GetPhaseResults() const
{
    return PhaseResults;
}


const TArray<FPlayerStatistics>& AYKStealGameState::GetPlayerStatistics() const
{
    return PlayerStatistics;
}

void AYKStealGameState::BeginPlay()
{
    Super::BeginPlay();

    // 로컬 PlayerController를 찾아 경기 UI 초기화를 요청함
    APlayerController* PlayerController =
        GetWorld()->GetFirstPlayerController();

    if (!PlayerController)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[StealUI] GameState BeginPlay: PlayerController not found.")
        );
        return;
    }

    AYKPlayerController* YKPlayerController =
        Cast<AYKPlayerController>(PlayerController);

    if (!YKPlayerController)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("[StealUI] Unexpected PlayerController class: %s"),
            *GetNameSafe(PlayerController)
        );
        return;
    }

    YKPlayerController->InitializeStealUI();
}