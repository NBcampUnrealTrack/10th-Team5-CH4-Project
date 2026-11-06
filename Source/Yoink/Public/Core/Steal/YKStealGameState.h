// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/YKGameState.h"
#include "Core/YKTypes.h"
#include "YKStealGameState.generated.h"

/**
 * 
 */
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
    void SetPhaseState(EYKPhase NewPhase, float EndServerTime);

    void SetPublicScores(const TArray<int32>& NewScores);

    void SetRemainingHighValueItemCount(int32 NewCount);


protected:

    // 현재 게임 단계
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Phase")
    EYKPhase CurrentPhase;

    // 현재 단계 종료 서버 시간
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Phase")
    float PhaseEndServerTime;

    // 공개 점수
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Score")
    TArray<int32> PublicScores;

    // 남은 고가치 아이템 개수
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Steal|Item")
    int32 RemainingHighValueItemCount;


    virtual void GetLifetimeReplicatedProps(
        TArray<FLifetimeProperty>& OutLifetimeProps
    ) const override;
};
