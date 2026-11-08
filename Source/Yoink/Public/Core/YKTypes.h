// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YKTypes.generated.h"

// 게임 진행 날짜
UENUM(BlueprintType)
enum class EYKPhase : uint8
{
    NotStarted UMETA(DisplayName = "Not Started"),

    FirstNight UMETA(DisplayName = "First Day"),

    FirstDay UMETA(DisplayName = "First Night"),

    SecondNight UMETA(DisplayName = "Second Day"),

    SecondDay UMETA(DisplayName = "Second Night"),

    ThirdDay UMETA(DisplayName = "Third Day"),

    ThirdNight UMETA(DisplayName = "Third Night"),

    Finished UMETA(DisplayName = "Finished")
};

// 팀 구분
UENUM(BlueprintType)
enum class EYKTeam : uint8
{
    Team0,
    Team1
};

// 아이템 상태
UENUM(BlueprintType)
enum class EYKItemState : uint8
{
    Idle,
    BeingStolen,
    Carried,
    Deposited
};

UENUM(BlueprintType)
enum class EYKMatchResult : uint8
{
    Undecided UMETA(DisplayName = "Undecided"),
    Team0Win UMETA(DisplayName = "Team 0 Win"),
    Team1Win UMETA(DisplayName = "Team 1 Win"),
    Draw UMETA(DisplayName = "Draw")
};