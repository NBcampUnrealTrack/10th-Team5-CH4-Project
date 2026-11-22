// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/YKTypes.h"
#include "Core/YKDataTables.h"
#include "YKStealPhaseData.generated.h"

// 단계별 정보
USTRUCT(BlueprintType)
struct FStealPhaseInfo
{
    GENERATED_BODY()

public:

    // 게임 단계
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    EYKPhase Phase;

    // 단계 진행 시간 (초)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    float Duration;

    // 단계 멈추는지 여부
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    bool IsPhaseStop;
};


// 단계별 데이터 에셋
UCLASS(BlueprintType)
class YOINK_API UYKStealPhaseData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

    // 게임 진행 단계 목록
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    TArray<FStealPhaseInfo> PhaseList;
};
