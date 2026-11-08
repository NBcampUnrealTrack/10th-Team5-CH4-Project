#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "YKGameState.generated.h"

//모든 클라가 볼 공개 경기 상태를 담는 기반 클래스임.
UCLASS()
class YOINK_API AYKGameState : public AGameState
{
	GENERATED_BODY()
};
