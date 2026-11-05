#include "AI/Police/YKAIPoliceCharacter.h"

#include "AI/Base/YKAIPatrolComponent.h"

AYKAIPoliceCharacter::AYKAIPoliceCharacter()
{
	PatrolComponent = CreateDefaultSubobject<UYKAIPatrolComponent>(TEXT("PatrolComponent"));
}
