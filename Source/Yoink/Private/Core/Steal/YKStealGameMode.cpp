// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/Steal/YKStealGameMode.h"
#include "Core/Steal/YKStealGameState.h"
#include "Core/Steal/YKStealPhaseData.h"
#include "Core/YKDataTables.h"
#include "Item/YKItemSpawnManager.h"
#include "Item/YKItemSpawnVolume.h"
#include "EngineUtils.h"

AYKStealGameMode::AYKStealGameMode()
{
    GameStateClass = AYKStealGameState::StaticClass();

    TeamScores.Init(0, 2);
}

void AYKStealGameMode::StartPlay()
{
    Super::StartPlay();

    if (!ItemSpawnManagerClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("ItemSpawnManagerClass is missing."));
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    ItemSpawnManager = GetWorld()->SpawnActor<AYKItemSpawnManager>(
        ItemSpawnManagerClass,
        FTransform::Identity,
        SpawnParams
    );

    if (!IsValid(ItemSpawnManager))
    {
        UE_LOG(LogTemp, Error,
            TEXT("Failed to spawn ItemSpawnManager."));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("ItemSpawnManager created successfully."));

    SpawnItemsForPhase(EYKPhase::NotStarted);

    if (!ValidatePhaseData())
    {
        return;
    }

    StartPhase(0);
}

void AYKStealGameMode::SpawnItemsForPhase(EYKPhase Phase)
{
    if (!HasAuthority() || !IsValid(ItemSpawnManager))
    {
        return;
    }

    int32 SpawnVolumeCount = 0;

    for (TActorIterator<AYKItemSpawnVolume> It(GetWorld()); It; ++It)
    {
        AYKItemSpawnVolume* SpawnVolume = *It;

        if (!IsValid(SpawnVolume))
        {
            continue;
        }

        SpawnVolumeCount++;
        SpawnVolume->SpawnInitialItems(ItemSpawnManager, Phase);
    }

    UE_LOG(LogTemp, Log,
        TEXT("Found SpawnVolumes: %d"),
        SpawnVolumeCount);

}




bool AYKStealGameMode::ValidatePhaseData() const
{
    if (!PhaseData)
    {
        UE_LOG(LogTemp, Error, TEXT("PhaseData is missing."));
        return false;
    }

    if (PhaseData->PhaseList.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("PhaseList is empty."));
        return false;
    }

    for (const FStealPhaseInfo& PhaseInfo : PhaseData->PhaseList)
    {
        if (PhaseInfo.Duration <= 0.0f)
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid phase duration."));
            return false;
        }

        if (PhaseInfo.Phase == EYKPhase::NotStarted || PhaseInfo.Phase == EYKPhase::Finished)
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid phase entry."));
            return false;
        }
    }

    return true;
}

void AYKStealGameMode::StartPhase(int32 PhaseIndex)
{

    if (!PhaseData || !PhaseData->PhaseList.IsValidIndex(PhaseIndex))
    {
        return;
    }

    CurrentPhaseIndex = PhaseIndex;

    const FStealPhaseInfo& PhaseInfo =
        PhaseData->PhaseList[CurrentPhaseIndex];

    AYKStealGameState* StealGameState =
        GetGameState<AYKStealGameState>();

    if (!StealGameState)
    {
        UE_LOG(LogTemp, Error, TEXT("StealGameState is missing."));
        return;
    }

    
    StealGameState->SetGameplayInputLocked(PhaseInfo.IsPhaseStop);

  
    const float ServerTime =
        StealGameState->GetServerWorldTimeSeconds();

   
    const float EndServerTime =
        ServerTime + PhaseInfo.Duration;

    
    StealGameState->SetPhaseState(
        PhaseInfo.Phase,
        EndServerTime,
        PhaseInfo.Duration
    );

    SpawnItemsForPhase(PhaseInfo.Phase);

    
    GetWorldTimerManager().ClearTimer(PhaseTimerHandle);

 
    GetWorldTimerManager().SetTimer(
        PhaseTimerHandle,
        this,
        &AYKStealGameMode::AdvancePhase,
        PhaseInfo.Duration,
        false
    );

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Phase Started: %d"),
        static_cast<int32>(PhaseInfo.Phase)
    );
}


void AYKStealGameMode::AdvancePhase()
{
    if (!HasAuthority())
    {
        return;
    }

    if (!PhaseData ||
        !PhaseData->PhaseList.IsValidIndex(CurrentPhaseIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("Phase Settlement Failed: Invalid Phase Data."));
        return;
    }

    
    const EYKPhase FinishedPhase =
        PhaseData->PhaseList[CurrentPhaseIndex].Phase;

    const int32 Team0Score = TeamScores[0];
    const int32 Team1Score = TeamScores[1];

    // 점수를 GameState에 먼저 공개
    PublishScores();

    // 승리 팀 판정
    EYKTeam WinnerTeam = EYKTeam::None;

    if (Team0Score > Team1Score)
    {
        WinnerTeam = EYKTeam::Team0;
    }
    else if (Team1Score > Team0Score)
    {
        WinnerTeam = EYKTeam::Team1;
    }

    // GameState에 페이즈 결과 기록
    AYKStealGameState* StealGameState =
        GetGameState<AYKStealGameState>();

    if (!StealGameState)
    {
        UE_LOG(LogTemp, Error,
            TEXT("StealGameState is missing."));
        return;
    }

    StealGameState->RecordPhaseResult(
        FinishedPhase,
        WinnerTeam
    );

    // 페이즈 정산 로그
    UE_LOG(LogTemp, Warning,
        TEXT("========== PHASE SETTLEMENT =========="));

    UE_LOG(LogTemp, Warning,
        TEXT("Finished Phase: %d"),
        static_cast<int32>(FinishedPhase));

    UE_LOG(LogTemp, Warning,
        TEXT("Team 0 Score: %d"),
        Team0Score);

    UE_LOG(LogTemp, Warning,
        TEXT("Team 1 Score: %d"),
        Team1Score);

    UE_LOG(LogTemp, Warning,
        TEXT("Phase Winner: %d"),
        static_cast<int32>(WinnerTeam));

    UE_LOG(LogTemp, Warning,
        TEXT("======================================"));

    
    const int32 NextPhaseIndex = CurrentPhaseIndex + 1;

    if (!PhaseData->PhaseList.IsValidIndex(NextPhaseIndex))
    {
        FinishMatch();
        return;
    }

    StartPhase(NextPhaseIndex);
}

void AYKStealGameMode::AddTeamScore(EYKTeam Team, int32 Points)
{
    
    if (!HasAuthority())
    {
        return;
    }
    
    if (Points == 0)
    {
        return;
    }

    const int32 TeamIndex = static_cast<int32>(Team);

    if (!TeamScores.IsValidIndex(TeamIndex))
    {
        return;
    }

    const int32 PreviousScore = TeamScores[TeamIndex];

    const int32 NewScore = FMath::Max(0, PreviousScore + Points);

    
    if (PreviousScore == NewScore)
    {
        return;
    }

    TeamScores[TeamIndex] = NewScore;

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            3.0f,
            FColor::Green,
            FString::Printf(
                TEXT("Team %d Score: %d -> %d"),
                TeamIndex,
                PreviousScore,
                NewScore
            )
        );
    }

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Team %d Score: %d"),
        TeamIndex,
        TeamScores[TeamIndex]
    );
}

void AYKStealGameMode::PublishScores()
{
    if (!HasAuthority())
    {
        return;
    }

    AYKStealGameState* StealGameState =
        GetGameState<AYKStealGameState>();

    if (!StealGameState)
    {
        UE_LOG(LogTemp, Error, TEXT("StealGameState is missing."));
        return;
    }

    StealGameState->SetPublicScores(TeamScores);

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Scores Published - Team0: %d, Team1: %d"),
        TeamScores[0],
        TeamScores[1]
    );
}

void AYKStealGameMode::FinishMatch()
{

    if (!HasAuthority())
    {
        return;
    }

    if (bIsMatchFinished)
    {
        return;
    }

    bIsMatchFinished = true;

    AYKStealGameState* StealGameState = GetGameState<AYKStealGameState>();

    if (!StealGameState)
    {
        UE_LOG(LogTemp, Error, TEXT("StealGameState is missing."));
        return;
    }

    PublishScores();

    EYKMatchResult Result = EYKMatchResult::Undecided;

    if (TeamScores[0] > TeamScores[1])
    {
        Result = EYKMatchResult::Team0Win;
    }
    else if (TeamScores[1] > TeamScores[0])
    {
        Result = EYKMatchResult::Team1Win;
    }
    else
    {
        Result = EYKMatchResult::Draw;
    }

    StealGameState->SetMatchResult(Result);

    
    StealGameState->SetPhaseState(
        EYKPhase::Finished,
        0.0f,
        0.0f
    );

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Match Finished. Result: %d"),
        static_cast<int32>(Result)
    );

    //혼자 실행(Standalone)이면 돌아갈 로비 서버가 없음. 지금 L_Title도 이 GameMode로 떠서 타이틀이 로비로 넘어가 버림
    if (GetNetMode() == NM_Standalone) { return; }

    //결과 화면을 보여 준 뒤 로비로 (로비가 방 목록을 다시 "대기 중"으로 돌림)
    GetWorldTimerManager().SetTimer(ReturnToLobbyTimerHandle, this, &AYKStealGameMode::ReturnToLobby, ResultDisplaySeconds, false);
}

void AYKStealGameMode::RequestReturnToLobby()
{
    // 서버에서만 실행
    if (!HasAuthority())
    {
        return;
    }

    // 경기 종료 여부 확인
    if (!bIsMatchFinished)
    {
        return;
    }

    // 자동 복귀 타이머 취소
    GetWorldTimerManager().ClearTimer(ReturnToLobbyTimerHandle);

    // 로비 복귀
    ReturnToLobby();
}

void AYKStealGameMode::ReturnToLobby()
{
    UE_LOG(LogTemp, Log, TEXT("[Match] 로비로 돌아갑니다: %s"), *LobbyMapPath);
    GetWorld()->ServerTravel(LobbyMapPath);
}
