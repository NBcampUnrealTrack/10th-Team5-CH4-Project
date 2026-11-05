#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "YKTitleGameMode.generated.h"

//타이틀 맵 규칙. 서버 접속 전 오프라인 화면이라 타이틀용 PlayerController만 지정
UCLASS()
class YOINK_API AYKTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
public:
	AYKTitleGameMode();
};
