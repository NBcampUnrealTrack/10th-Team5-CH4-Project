#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "YKGameMode.generated.h"

//인게임 GameMode 공용 뼈대임. 클래스 연결과 스폰을 맡고, 모드별 규칙은 자식 클래스(AYKStealGameMode 등)가 맡음
UCLASS()
class YOINK_API AYKGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AYKGameMode();
};
