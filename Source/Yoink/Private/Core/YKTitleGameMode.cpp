#include "Core/YKTitleGameMode.h"
#include "Characters/YKTitlePlayerController.h"

AYKTitleGameMode::AYKTitleGameMode()
{
	//타이틀 전용 컨트롤러
	PlayerControllerClass = AYKTitlePlayerController::StaticClass();
}
