// Fill out your copyright notice in the Description page of Project Settings.


#include "Core/Steal/YKStealGameMode.h"
#include "AI/Police/YKAIPoliceSpawner.h"
#include "Core/Steal/YKStealGameState.h"
#include "Core/Steal/YKStealPhaseData.h"
#include "Core/YKDataTables.h"
#include "Item/YKItemSpawnManager.h"
#include "Item/YKItemSpawnVolume.h"
#include "EngineUtils.h"
#include "Core/YKPlayerState.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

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

    //누리 서버: 인트로 영상 동안 NotStarted로 유지 (클라 YKPlayerController::TryShowMatchIntro가 NotStarted일 때만 영상을 띄우고, 페이즈가 바뀌면 내림)
    //PhaseData 첫 칸이 이미 NotStarted면 그 시간을 그대로 씀
    if (MatchIntroSeconds > 0.0f && PhaseData->PhaseList[0].Phase != EYKPhase::NotStarted)
    {
        if (AYKStealGameState* StealGameState = GetGameState<AYKStealGameState>())
        {
            StealGameState->SetGameplayInputLocked(true);
            StealGameState->SetPhaseState(EYKPhase::NotStarted,
                StealGameState->GetServerWorldTimeSeconds() + MatchIntroSeconds, MatchIntroSeconds);
        }
        GetWorldTimerManager().SetTimer(MatchIntroTimerHandle, this, &AYKStealGameMode::StartFirstPhase, MatchIntroSeconds, false);
        return;
    }

    StartFirstPhase();
}

void AYKStealGameMode::StartFirstPhase()
{
    StartPhase(0);

    //첫 페이즈 아이템을 뿌린 뒤에 켜야 경찰이 아이템과 겹치지 않는 빈자리에 생김. 이미 켜져 있으면 스포너가 무시함
    for (TActorIterator<AYKAIPoliceSpawner> It(GetWorld()); It; ++It)
    {
        It->StartSpawning();
    }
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

void AYKStealGameMode::ResetPlayersToTeamSpawnPoints()
{
    if (!HasAuthority())
    {
        return;
    }

    // 팀별 스폰 위치 수집
    TArray<APlayerStart*> Team0SpawnPoints;
    TArray<APlayerStart*> Team1SpawnPoints;

    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        APlayerStart* SpawnPoint = *It;

        if (!IsValid(SpawnPoint))
        {
            continue;
        }

        if (SpawnPoint->ActorHasTag(TEXT("Team0")))
        {
            Team0SpawnPoints.Add(SpawnPoint);
        }
        else if (SpawnPoint->ActorHasTag(TEXT("Team1")))
        {
            Team1SpawnPoints.Add(SpawnPoint);
        }
    }

    // 팀별 스폰 인덱스
    int32 Team0Index = 0;
    int32 Team1Index = 0;

    // 모든 플레이어 순회
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PlayerController = It->Get();

        if (!IsValid(PlayerController))
        {
            continue;
        }

        AYKPlayerState* PlayerState =
            PlayerController->GetPlayerState<AYKPlayerState>();

        APawn* PlayerPawn = PlayerController->GetPawn();

        if (!IsValid(PlayerState) || !IsValid(PlayerPawn))
        {
            continue;
        }

        APlayerStart* TargetSpawnPoint = nullptr;

        // 팀 확인
        switch (PlayerState->GetTeamId())
        {
        case EYKTeam::Team0:

            if (Team0SpawnPoints.IsValidIndex(Team0Index))
            {
                TargetSpawnPoint = Team0SpawnPoints[Team0Index];
                Team0Index++;
            }

            break;

        case EYKTeam::Team1:

            if (Team1SpawnPoints.IsValidIndex(Team1Index))
            {
                TargetSpawnPoint = Team1SpawnPoints[Team1Index];
                Team1Index++;
            }

            break;

        default:
            continue;
        }

        if (!IsValid(TargetSpawnPoint))
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("[Spawn] No available spawn point for player: %s"),
                *PlayerState->GetPlayerName()
            );

            continue;
        }

        //누리 서버: 기지에 쌓인 물건이나 먼저 옮긴 플레이어와 겹치면 끼임 → 막히면 가장 가까운 빈 자리로 보정 (엔진 PlayerStart 배치와 같은 함수)
        FVector SpawnLocation = TargetSpawnPoint->GetActorLocation();
        if (!GetWorld()->FindTeleportSpot(PlayerPawn, SpawnLocation, TargetSpawnPoint->GetActorRotation()))
        {
            UE_LOG(LogTemp, Warning, TEXT("[Spawn] %s 주변에 빈 자리가 없어 원래 위치로 이동"), *TargetSpawnPoint->GetName());
        }

        // 캐릭터 위치 및 방향 변경
        PlayerPawn->SetActorLocationAndRotation(
            SpawnLocation,
            TargetSpawnPoint->GetActorRotation(),
            false,
            nullptr,
            ETeleportType::TeleportPhysics
        );

        // 플레이어 시점도 스폰 위치 방향에 맞춤
        PlayerController->SetControlRotation(
            TargetSpawnPoint->GetActorRotation()
        );

        UE_LOG(
            LogTemp,
            Log,
            TEXT("[Spawn] %s moved to %s"),
            *PlayerState->GetPlayerName(),
            *TargetSpawnPoint->GetName()
        );
    }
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

    // 페이즈 시작 시 모든 플레이어를 팀별 스폰 위치로 이동
    ResetPlayersToTeamSpawnPoints();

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

    //누리 서버: 화면 초록 글자(Team N Score) 삭제. 같은 내용은 아래 로그에 남음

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

    //결과 화면에서 경찰이 계속 쫓지 않게 스포너가 만든 경찰을 없앰
    for (TActorIterator<AYKAIPoliceSpawner> It(GetWorld()); It; ++It)
    {
        It->StopSpawning();
    }

    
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
