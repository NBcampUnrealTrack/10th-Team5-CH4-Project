// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/YKGameMode.h"
#include "YKStealGameMode.generated.h"

class UYKStealPhaseData;
class AYKItemSpawnManager;
enum class EYKTeam : uint8;
enum class EYKPhase : uint8;

UCLASS()
class YOINK_API AYKStealGameMode : public AYKGameMode
{
	GENERATED_BODY()

public:

	AYKStealGameMode();

    // 팀 점수 추가
    void AddTeamScore(EYKTeam Team, int32 Points);
	
    // 팀 점수 공개
    void PublishScores();

    // 경기 종료 및 승자 판정
    void FinishMatch();

    // 생성할 스폰 매니저 클래스
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steal|Spawn")
    TSubclassOf<AYKItemSpawnManager> ItemSpawnManagerClass;

    // 런타임에 생성된 스폰 매니저
    UPROPERTY(Transient)
    TObjectPtr<AYKItemSpawnManager> ItemSpawnManager;

    AYKItemSpawnManager* GetItemSpawnManager() const
    {
        return ItemSpawnManager;
    }

    // 경기 종료 후 로비 복귀 요청 처리
    void RequestReturnToLobby();

protected:

    // 게임 시작 시 호출
    virtual void StartPlay() override;

    // 현재 단계 시작
    void StartPhase(int32 PhaseIndex);

    //현재 단계에 맞는 볼륨의 아이템을 생성함
    void SpawnItemsForPhase(EYKPhase Phase);

    // 모든 플레이어를 팀별 스폰 위치로 이동
    void ResetPlayersToTeamSpawnPoints();

    // 다음 단계로 전환
    void AdvancePhase();

    //누리 서버: 인트로가 끝나면 첫 페이즈를 시작하고 경찰 스폰을 켬
    void StartFirstPhase();

    //누리 서버: 경기 맵에 들어온 뒤 인트로 영상(Yoink_Intro.mp4 19.9초)을 보여 줄 시간(초). 이 동안 NotStarted로 둬서 클라가 영상을 띄움. 0이면 바로 시작
    //맵 이동이 늦게 끝난 사람도 영상을 끝까지 보게 약 2초 여유를 둠 (21초는 끝이 잘리고 23초는 대기 문구가 오래 보임)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steal|Match")
    float MatchIntroSeconds = 22.0f;

    FTimerHandle MatchIntroTimerHandle;

    // 단계 데이터 검증
    bool ValidatePhaseData() const;


    // 서버에서 관리하는 실제 팀 점수
    TArray<int32> TeamScores;

    // 경기 종료 여부
    bool bIsMatchFinished = false;


protected:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steal|Phase")
	TObjectPtr<UYKStealPhaseData> PhaseData;

    // 현재 단계 인덱스
    int32 CurrentPhaseIndex = INDEX_NONE;

    // 단계 전환 타이머
    FTimerHandle PhaseTimerHandle;

    //경기 결과를 보여 줄 시간(초). 지나면 모두 로비로 돌아감
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steal|Match")
    float ResultDisplaySeconds = 10.0f;

    //돌아갈 로비 맵 경로
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steal|Match")
    FString LobbyMapPath = TEXT("/Game/AYoink/Maps/L_Lobby");

private:
    //결과 화면 시간이 끝나면 부름. 모두 로비 맵으로 서버 트래블
    void ReturnToLobby();

    FTimerHandle ReturnToLobbyTimerHandle;
};
