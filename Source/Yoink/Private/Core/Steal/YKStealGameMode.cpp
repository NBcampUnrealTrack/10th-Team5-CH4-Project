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

    // Team0, Team1 점수 초기화
    TeamScores.Init(0, 2);
}

void AYKStealGameMode::StartPlay()
{
    Super::StartPlay();

    // 스폰 매니저 생성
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

    // 레벨에 배치된 모든 SpawnVolume 탐색
    int32 SpawnVolumeCount = 0;

    for (TActorIterator<AYKItemSpawnVolume> It(GetWorld()); It; ++It)
    {
        AYKItemSpawnVolume* SpawnVolume = *It;

        if (!IsValid(SpawnVolume))
        {
            continue;
        }

        SpawnVolumeCount++;

        // Manager를 전달하고 초기 아이템 스폰
        SpawnVolume->SpawnInitialItems(ItemSpawnManager);
    }

    UE_LOG(LogTemp, Log,
        TEXT("Found SpawnVolumes: %d"),
        SpawnVolumeCount);

    // 기존 PhaseData 검증
    if (!ValidatePhaseData())
    {
        return;
    }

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

    // DataAsset에 설정된 페이즈 정지 여부에 따라 입력 잠금
    StealGameState->SetGameplayInputLocked(PhaseInfo.IsPhaseStop);

    // 서버 기준 현재 시간
    const float ServerTime =
        StealGameState->GetServerWorldTimeSeconds();

    // 단계 종료 시간 계산
    const float EndServerTime =
        ServerTime + PhaseInfo.Duration;

    // GameState에 단계 정보 전달
    StealGameState->SetPhaseState(
        PhaseInfo.Phase,
        EndServerTime,
        PhaseInfo.Duration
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
    // 서버에서만 실행
    if (!HasAuthority())
    {
        return;
    }

    // 현재 페이즈 정보 확인
    if (!PhaseData ||
        !PhaseData->PhaseList.IsValidIndex(CurrentPhaseIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("Phase Settlement Failed: Invalid Phase Data."));
        return;
    }

    // 현재 종료된 페이즈
    const EYKPhase FinishedPhase =
        PhaseData->PhaseList[CurrentPhaseIndex].Phase;

    // 팀별 누적 점수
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

    // 다음 페이즈 확인
    const int32 NextPhaseIndex = CurrentPhaseIndex + 1;

    if (!PhaseData->PhaseList.IsValidIndex(NextPhaseIndex))
    {
        FinishMatch();
        return;
    }

    // 다음 페이즈 시작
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

    // 변경 전 점수
    const int32 PreviousScore = TeamScores[TeamIndex];

    // 변경 후 점수 계산
    const int32 NewScore = FMath::Max(0, PreviousScore + Points);

    // 실제 점수가 변경되지 않았다면 종료
    if (PreviousScore == NewScore)
    {
        return;
    }

    // 점수 적용
    TeamScores[TeamIndex] = NewScore;

    // 화면에 디버그 메시지 출력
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
        0.0f,
        0.0f
    );

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Match Finished. Result: %d"),
        static_cast<int32>(Result)
    );
}
