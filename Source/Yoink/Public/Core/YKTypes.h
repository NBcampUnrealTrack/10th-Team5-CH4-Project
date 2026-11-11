// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YKTypes.generated.h"

// 게임 진행 날짜
UENUM(BlueprintType)
enum class EYKPhaseTemp : uint8
{
    NotStarted UMETA(DisplayName = "Not Started"),

    FirstDay UMETA(DisplayName = "First Day"),

    FirstNight UMETA(DisplayName = "First Night"),

    SecondNight UMETA(DisplayName = "Second Day"),

    SecondDay UMETA(DisplayName = "Second Night"),

    ThirdDay UMETA(DisplayName = "Third Day"),

    ThirdNight UMETA(DisplayName = "Third Night"),

    Finished UMETA(DisplayName = "Finished")
};

// 팀 구분
UENUM(BlueprintType)
enum class EYKTeamTemp : uint8
{
    Team0,
    Team1
};

// 아이템 상태
UENUM(BlueprintType)
enum class EYKItemStateTemp : uint8
{
    //Idle,
    //BeingStolen,
    //Carried,
    //Deposited,
    World,          // 월드에 배치된 상태
    BeingStolen,    // 누군가 훔치는 중
    Carried,        // 플레이어가 운반 중
    Dropped,        // 플레이어가 떨어뜨린 상태
    Deposited       // 기지에 반납된 상태
};

UENUM(BlueprintType)
enum class EYKMatchResultTemp : uint8
{
    Undecided UMETA(DisplayName = "Undecided"),
    Team0Win UMETA(DisplayName = "Team 0 Win"),
    Team1Win UMETA(DisplayName = "Team 1 Win"),
    Draw UMETA(DisplayName = "Draw")
};