// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/YKAnimInstance.h"

#include "GameFramework/Character.h"
#include "Components/YKCharacterMovementComponent.h"

void UYKAnimInstance::NativeUpdateAnimation(float InDeltaSeconds)
{
	Super::NativeUpdateAnimation(InDeltaSeconds);

	//에디터 미리보기나 소유자 변경 중에는 캐릭터가 없을 수 있으므로 이전 값을 남기지 않음
	Velocity = FVector::ZeroVector;
	GroundSpeed = 0.0f;
	LocomotionPlayRate = 1.0f;
	bShouldMove = false;
	bIsInAir = false;

	const ACharacter* OwnerCharacter = Cast<ACharacter>(TryGetPawnOwner());
	if (!IsValid(OwnerCharacter))
	{
		return;
	}

	const UCharacterMovementComponent* MovementComponent = OwnerCharacter->GetCharacterMovement();
	if (!IsValid(MovementComponent))
	{
		return;
	}

	//실제 속도는 BlendSpace에 전달하고, 이동 상태는 속도와 입력 기반 가속도를 함께 확인함
	Velocity = OwnerCharacter->GetVelocity();
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MovementThreshold && MovementComponent->GetCurrentAcceleration().SizeSquared() > 0.0f;
	bIsInAir = MovementComponent->IsFalling();

	//스태미나와 이동 상태를 반영한 질주 판정을 사용함
	const auto* YKMovement = Cast<UYKCharacterMovementComponent>(MovementComponent);
	if (YKMovement && YKMovement->IsSprinting())
	{
		LocomotionPlayRate = SprintPlayRate;
	}
}

