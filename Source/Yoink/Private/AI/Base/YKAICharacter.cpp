#include "AI/Base/YKAICharacter.h"

#include "Net/UnrealNetwork.h"

AYKAICharacter::AYKAICharacter()
{
	//레벨에 놓아도, 경기 중 스폰해도 AIController가 붙게 함
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AYKAICharacter::SetLookingAround(bool bNewLookingAround)
{
	if (bLookingAround == bNewLookingAround)
	{
		return;
	}

	bLookingAround = bNewLookingAround;
	//서버는 RepNotify가 자동으로 불리지 않아서 직접 알림
	OnRep_LookingAround();
}

void AYKAICharacter::OnRep_LookingAround()
{
}

void AYKAICharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKAICharacter, bLookingAround);
}
