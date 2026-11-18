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

    // Team0, Team1 � 珥湲고
    TeamScores.Init(0, 2);
}

void AYKStealGameMode::StartPlay()
{
    Super::StartPlay();

    // ㅽ 留ㅻ� 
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

    // 湲곗〈 PhaseData 寃利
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

    // �踰⑥ 諛곗 紐⑤ SpawnVolume 
    int32 SpawnVolumeCount = 0;

    for (TActorIterator<AYKItemSpawnVolume> It(GetWorld()); It; ++It)
    {
        AYKItemSpawnVolume* SpawnVolume = *It;

        if (!IsValid(SpawnVolume))
        {
            continue;
        }

        SpawnVolumeCount++;

        // Manager瑜 �ы怨 珥湲 댄 ㅽ
        SpawnVolume->SpawnInitialItems(ItemSpawnManager, Phase);
    }

    UE_LOG(LogTemp, Log,
        TEXT("Found SpawnVolumes: %d"),
        SpawnVolumeCount);

}




// 곗댄 寃利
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

// ④ 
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

    // DataAsset ㅼ 댁 �吏 щ 곕 � 湲
    StealGameState->SetGameplayInputLocked(PhaseInfo.IsPhaseStop);

    // 踰 湲곗  媛
    const float ServerTime =
        StealGameState->GetServerWorldTimeSeconds();

    // ④ 醫猷 媛 怨
    const float EndServerTime =
        ServerTime + PhaseInfo.Duration;

    // GameState ④ �蹂 �
    StealGameState->SetPhaseState(
        PhaseInfo.Phase,
        EndServerTime,
        PhaseInfo.Duration
    );

    SpawnItemsForPhase(PhaseInfo.Phase);

    // 湲곗〈 대㉧ �嫄
    GetWorldTimerManager().ClearTimer(PhaseTimerHandle);

    // ④ 醫猷  ㅼ ④ ㅽ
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

// ㅼ ④ �
void AYKStealGameMode::AdvancePhase()
{
    // 踰留 ㅽ
    if (!HasAuthority())
    {
        return;
    }

    //  댁 �蹂 
    if (!PhaseData ||
        !PhaseData->PhaseList.IsValidIndex(CurrentPhaseIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("Phase Settlement Failed: Invalid Phase Data."));
        return;
    }

    //  醫猷 댁
    const EYKPhase FinishedPhase =
        PhaseData->PhaseList[CurrentPhaseIndex].Phase;

    // 蹂 � �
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

    // ㅼ 댁 
    const int32 NextPhaseIndex = CurrentPhaseIndex + 1;

    if (!PhaseData->PhaseList.IsValidIndex(NextPhaseIndex))
    {
        FinishMatch();
        return;
    }

    // ㅼ 댁 
    StartPhase(NextPhaseIndex);
}

void AYKStealGameMode::AddTeamScore(EYKTeam Team, int32 Points)
{
    // 踰留 � 蹂寃
    if (!HasAuthority())
    {
        return;
    }
    
    // 0� 臾댁
    if (Points == 0)
    {
        return;
    }

    const int32 TeamIndex = static_cast<int32>(Team);

    // ⑦ 몄 
    if (!TeamScores.IsValidIndex(TeamIndex))
    {
        return;
    }

    // 蹂寃 � �
    const int32 PreviousScore = TeamScores[TeamIndex];

    // 蹂寃  � 怨
    const int32 NewScore = FMath::Max(0, PreviousScore + Points);

    // ㅼ �媛 蹂寃쎈吏 ㅻ㈃ 醫猷
    if (PreviousScore == NewScore)
    {
        return;
    }

    // � �
    TeamScores[TeamIndex] = NewScore;

    // 硫댁 踰洹 硫吏 異�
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
    // 踰留 ㅽ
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

    // ㅼ �瑜 怨듦 �濡 �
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

    // 대� 寃쎄린媛 醫猷ㅻ㈃ ㅽ吏 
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

    // 理醫 � 怨듦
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

    // 寃쎄린 寃곌낵 �
    StealGameState->SetMatchResult(Result);

    // 寃쎄린 醫猷 濡 蹂寃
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

void AYKStealGameMode::ReturnToLobby()
{
    UE_LOG(LogTemp, Log, TEXT("[Match] 로비로 돌아갑니다: %s"), *LobbyMapPath);
    GetWorld()->ServerTravel(LobbyMapPath);
}
