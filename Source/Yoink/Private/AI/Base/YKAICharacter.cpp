#include "AI/Base/YKAICharacter.h"

#include "Net/UnrealNetwork.h"

AYKAICharacter::AYKAICharacter()
{
	//레벨에 놓아도, 경기 중 스폰해도 AIController가 붙게 함
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AYKAICharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKAICharacter, bLookingAround);
}
