#include "Components/YKSoundComponent.h"

#include "Components/YKCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Perception/AISense_Hearing.h"
#include "TimerManager.h"

void UYKSoundComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetOwner()->HasAuthority())
	{
		//경찰이 소리를 잊는 시간 1초보다 짧게 내서 움직이는 동안 계속 들리게 함
		GetWorld()->GetTimerManager().SetTimer(FootstepTimer, this, &UYKSoundComponent::ReportFootstep, 0.5f, true);
	}
}

void UYKSoundComponent::ReportSound(float Range)
{
	UAISense_Hearing::ReportNoiseEvent(this, GetOwner()->GetActorLocation(), 1.0f, GetOwner(), Range);
}

void UYKSoundComponent::ReportFootstep()
{
	const ACharacter* Character = GetOwner<ACharacter>();
	const UYKCharacterMovementComponent* Movement = Character ? Cast<UYKCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	if (Movement && Movement->IsMovingOnGround() && !Character->GetVelocity().IsNearlyZero())
	{
		ReportSound(Movement->IsSprinting() ? SprintSoundRange : WalkSoundRange);
	}
}
