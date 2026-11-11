// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/Steal/YKStealGameMode.h"
#include "Core/Steal/YKStealGameState.h"
#include "Core/Steal/YKStealPhaseData.h"
#include "Core/YKDataTables.h"


AYKStealGameMode::AYKStealGameMode()
{
    GameStateClass = AYKStealGameState::StaticClass();

    // Team0, Team1 점수 초기화
    TeamScores.Init(0, 2);
}

void AYKStealGameMode::StartPlay()
{
    Super::StartPlay();

    UE_LOG(LogTemp, Warning,
        TEXT("Current GameMode: %s"),
        *GetClass()->GetName());

    UE_LOG(LogTemp, Warning,
        TEXT("PhaseData: %s"),
        *GetNameSafe(PhaseData));

    if (!ValidatePhaseData())
    {
        return;
    }

    // 첫 번째 단계 시작
    StartPhase(0);
}




// 데이터 검증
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

// 단계 시작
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

    // 서버 기준 현재 시간
    const float ServerTime =
        StealGameState->GetServerWorldTimeSeconds();

    // 단계 종료 시간 계산
    const float EndServerTime =
        ServerTime + PhaseInfo.Duration;

    // GameState에 단계 정보 전달
    StealGameState->SetPhaseState(
        PhaseInfo.Phase,
        EndServerTime
    );

    // 기존 타이머 제거
    GetWorldTimerManager().ClearTimer(PhaseTimerHandle);

    // 단계 종료 후 다음 단계 실행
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

// 다음 단계 전환
void AYKStealGameMode::AdvancePhase()
{
    const int32 NextPhaseIndex = CurrentPhaseIndex + 1;

    // 마지막 단계인지 확인
    if (!PhaseData ||
        !PhaseData->PhaseList.IsValidIndex(NextPhaseIndex))
    {
        FinishMatch();
        return;
    }

    // 다음 단계 시작
    StartPhase(NextPhaseIndex);


}

void AYKStealGameMode::AddTeamScore(EYKTeam Team, int32 Points)
{
    // 서버에서만 점수 변경
    if (!HasAuthority())
    {
        return;
    }
    
    // 0점은 무시
    if (Points == 0)
    {
        return;
    }

    const int32 TeamIndex = static_cast<int32>(Team);

    // 유효한 팀인지 확인
    if (!TeamScores.IsValidIndex(TeamIndex))
    {
        return;
    }

    TeamScores[TeamIndex] += Points;
    TeamScores[TeamIndex] = FMath::Max(0, TeamScores[TeamIndex] + Points);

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
    // 서버에서만 실행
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

    // 실제 점수를 공개 점수로 전달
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

    // 이미 경기가 종료되었다면 실행하지 않음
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

    // 최종 점수 공개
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

    // 경기 결과 저장
    StealGameState->SetMatchResult(Result);

    // 경기 종료 상태로 변경
    StealGameState->SetPhaseState(
        EYKPhase::Finished,
        0.0f
    );

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Match Finished. Result: %d"),
        static_cast<int32>(Result)
    );
}
