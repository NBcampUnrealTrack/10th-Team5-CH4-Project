#include "AI/Base/YKAICharacter.h"

AYKAICharacter::AYKAICharacter()
{
	//레벨에 놓아도, 경기 중 스폰해도 AIController가 붙게 함
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}
