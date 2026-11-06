#include "Core/YKGameMode.h"
#include "Characters/YKPlayerController.h"
#include "Core/YKGameState.h"
#include "Core/YKPlayerState.h"
#include "UObject/ConstructorHelpers.h"


AYKGameMode::AYKGameMode()
{
	PlayerControllerClass = AYKPlayerController::StaticClass();
	GameStateClass = AYKGameState::StaticClass();
	PlayerStateClass = AYKPlayerState::StaticClass();

	//일단 현재 C++ 캐릭터는 메시가 없어서 메시가 들어 있는 BP 캐릭터를 기본 폰으로 씀
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnClassFinder(TEXT("/Game/AYoink/Characters/Blueprints/BP_YKPlayerCharacter"));
	if (PlayerPawnClassFinder.Succeeded())
	{
		DefaultPawnClass = PlayerPawnClassFinder.Class;
	}
}