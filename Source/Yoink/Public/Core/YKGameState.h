#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "YKGameState.generated.h"

//모든 클라가 볼 공개 경기 상태를 담는 기반 클래스임. AGameMode와 함께 쓰려면 부모를 AGameState로 바꿔야 함
UCLASS()
class YOINK_API AYKGameState : public AGameStateBase
{
	GENERATED_BODY()
};
