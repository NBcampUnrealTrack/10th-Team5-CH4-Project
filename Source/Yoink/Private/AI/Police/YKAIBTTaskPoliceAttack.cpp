#include "AI/Police/YKAIBTTaskPoliceAttack.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "GameFramework/Pawn.h"

UYKAIBTTaskPoliceAttack::UYKAIBTTaskPoliceAttack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("경찰 공격");
}

bool UYKAIBTTaskPoliceAttack::BeginAttack(APawn& AttackerPawn, AActor& TargetActor)
{
	AYKAIPoliceCharacter* PoliceCharacter = Cast<AYKAIPoliceCharacter>(&AttackerPawn);
	return PoliceCharacter && PoliceCharacter->StartAttack(&TargetActor);
}

bool UYKAIBTTaskPoliceAttack::IsAttacking(const APawn& AttackerPawn) const
{
	const AYKAIPoliceCharacter* PoliceCharacter = Cast<AYKAIPoliceCharacter>(&AttackerPawn);
	return PoliceCharacter && PoliceCharacter->IsAttacking();
}
