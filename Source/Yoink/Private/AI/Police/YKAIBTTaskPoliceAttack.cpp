#include "AI/Police/YKAIBTTaskPoliceAttack.h"

#include "GameFramework/Character.h"

UYKAIBTTaskPoliceAttack::UYKAIBTTaskPoliceAttack(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NodeName = TEXT("경찰 공격");
}

bool UYKAIBTTaskPoliceAttack::PerformAttack(APawn& AttackerPawn, AActor& TargetActor)
{
	ACharacter* TargetCharacter = Cast<ACharacter>(&TargetActor);
	if (!TargetCharacter)
	{
		return false;
	}

	const FVector KnockbackDirection = (TargetCharacter->GetActorLocation() - AttackerPawn.GetActorLocation()).GetSafeNormal2D();
	TargetCharacter->LaunchCharacter(KnockbackDirection * KnockbackSpeed + FVector::UpVector * KnockbackUpSpeed, true, true);

	UE_LOG(LogTemp, Log, TEXT("[PoliceAttack][Server] %s hit %s."), *AttackerPawn.GetName(), *TargetCharacter->GetName());
	return true;
}
