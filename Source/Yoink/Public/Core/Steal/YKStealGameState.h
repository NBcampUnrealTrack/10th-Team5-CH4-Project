// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/YKGameState.h"
#include "Core/YKTypes.h"
#include "Core/YKDataTables.h"
#include "YKStealGameState.generated.h"

// 점수 변경 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPublicScoresChanged);

// 페이즈 변경 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPhaseChanged);

// 게임 입력 잠금 변경 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGameplayInputLockChanged);

class APlayerState;

UCLASS()
class YOINK_API AYKStealGameState : public AYKGameState
{
	GENERATED_BODY()
	
public:

    AYKStealGameState();

    // 현재 게임 단계 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Phase")
    EYKPhase GetCurrentPhase() const;

    // 현재 단계 종료 서버 시간 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Phase")
    float GetPhaseEndServerTime() const;

    // 공개 점수 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Score")
    const TArray<int32>& GetPublicScores() const;

    // 남은 고가치 아이템 개수 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Item")
    int32 GetRemainingHighValueItemCount() const;

    // 서버에서만 호출하는 상태 변경 함수
    void SetPhaseState(
        EYKPhase NewPhase,
        float EndServerTime,
        float Duration
    );

    void SetPublicScores(const TArray<int32>& NewScores);

    void SetRemainingHighValueItemCount(int32 NewCount);

    //남은 페이즈 시간 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Phase")
    float GetRemainingPhaseTime() const;

    // 경기 결과 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Result")
    EYKMatchResult GetMatchResult() const;

    // 게임 플레이 입력 잠금 상태
    UPROPERTY(ReplicatedUsing = OnRep_GameplayInputLocked, BlueprintReadOnly, Category = "Steal|Control")
    bool bGameplayInputLocked = false;

    // 경기 결과 설정
    void SetMatchResult(EYKMatchResult NewResult);

    // 게임 입력 잠금 상태 반환
    UFUNCTION(BlueprintPure, Category = "Steal|Control")
    bool IsGameplayInputLocked() const;

    // 서버에서 게임 입력 잠금 설정
    void SetGameplayInputLocked(bool bLocked);

    // 점수 변경 이벤트
    UPROPERTY(BlueprintAssignable, Category = "Steal|Score")
    FOnPublicScoresChanged OnPublicScoresChanged;

    // 페이즈 변경 이벤트
    UPROPERTY(BlueprintAssignable, Category = "Steal|Phase")
    FOnPhaseChanged OnPhaseChanged;

    // 입력 잠금 변경 이벤트
    UPROPERTY(BlueprintAssignable, Category = "Steal|Input")
    FOnGameplayInputLockChanged OnGameplayInputLockChanged;

    //전체 지속 시간 Getter
    UFUNCTION(BlueprintPure, Category = "Steal|Phase")
    float GetPhaseDuration() const;

// ---------------------------------------------------------------
// 경기 결과 관리
// ---------------------------------------------------------------

// 페이즈 결과 기록
    void RecordPhaseResult(EYKPhase Phase, EYKTeam WinnerTeam);

    // 플레이어가 훔친 가치 누적
    void AddPlayerStolenValue(APlayerState* Player, int32 Value);

    // 플레이어 상태이상 적용 횟수 증가
    void AddPlayerStatusEffect(APlayerState* Player);

    // 결과 배열 반환
    const TArray<FPhaseResult>& GetPhaseResults() const;
    const TArray<FPlayerStatistics>& GetPlayerStatistics() const;

protected:

    // 현재 게임 단계
    UPROPERTY(ReplicatedUsing = OnRep_CurrentPhase, BlueprintReadOnly, Category = "Steal|Phase")
    EYKPhase CurrentPhase;

    // 현재 단계 종료 서버 시간
    UPROPERTY(ReplicatedUsing = OnRep_PhaseEndServerTime, BlueprintReadOnly, Category = "Steal|Phase")
    float PhaseEndServerTime;

    // 현재 페이즈 전체 지속 시간
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Phase")
    float PhaseDuration;

    // 공개 점수
    UPROPERTY(ReplicatedUsing = OnRep_PublicScores, BlueprintReadOnly, Category = "Steal|Score")
    TArray<int32> PublicScores;

    // 남은 고가치 아이템 개수
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Item")
    int32 RemainingHighValueItemCount;

    // 현재 경기 결과
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Result")
    EYKMatchResult MatchResult;

    // 복제 등록
    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;

    // 페이즈 변경 시 호출
    UFUNCTION()
    void OnRep_CurrentPhase();

    UFUNCTION()
    void OnRep_PhaseEndServerTime();

    // 점수 변경 시 호출
    UFUNCTION()
    void OnRep_PublicScores();

    // 입력 잠금 상태 변경 시 호출
    UFUNCTION()
    void OnRep_GameplayInputLocked();

    // 페이즈별 경기 결과
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Result")
    TArray<FPhaseResult> PhaseResults;

    // 플레이어별 경기 통계
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Result")
    TArray<FPlayerStatistics> PlayerStatistics;

    protected:

        // GameState 초기화
        virtual void BeginPlay() override;
};
