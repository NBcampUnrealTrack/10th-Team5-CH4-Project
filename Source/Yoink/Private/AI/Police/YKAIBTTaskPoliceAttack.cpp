#include "AI/Police/YKAIBTTaskPoliceAttack.h"

#include "Components/YKStatusEffectComponent.h"
#include "GameFramework/Pawn.h"

UYKAIBTTaskPoliceAttack::UYKAIBTTaskPoliceAttack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("경찰 공격");
}

bool UYKAIBTTaskPoliceAttack::PerformAttack(APawn& AttackerPawn, AActor& TargetActor)
{
	UYKStatusEffectComponent* StatusEffectComponent = TargetActor.FindComponentByClass<UYKStatusEffectComponent>();
	if (!StatusEffectComponent)
	{
		return false;
	}

	StatusEffectComponent->ApplyRagdoll(TargetActor.GetActorLocation() - AttackerPawn.GetActorLocation(), Damage);

	UE_LOG(LogTemp, Log, TEXT("[PoliceAttack][Server] %s hit %s."), *AttackerPawn.GetName(), *TargetActor.GetName());
	return true;
}
