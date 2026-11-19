// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/YKAnimInstance.h"

#include "GameFramework/Character.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Characters/YKPlayerCharacter.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<float> CVarWallEnterTime(TEXT("yk.WallSlide.EnterTime"), 0.30f,
		TEXT("Seconds for a full two-hand to one-hand blend; 0 is immediate."));
	TAutoConsoleVariable<float> CVarWallReturnTime(TEXT("yk.WallSlide.ReturnTime"), 0.20f,
		TEXT("Seconds for a full one-hand to two-hand blend; 0 is immediate."));
}

void UYKAnimInstance::NativeUpdateAnimation(float InDeltaSeconds)
{
	Super::NativeUpdateAnimation(InDeltaSeconds);

	//에디터 미리보기나 소유자 변경 중에는 캐릭터가 없을 수 있으므로 이전 값을 남기지 않음
	const float PreviousWallPose = bIsWallSliding ? ShimmyDirection : 0.0f;
	//벽에서 떨어진 뒤 벽 상태가 빠져나가며 섞이는 동안 마지막 팔 자세를 유지하려고 보관함
	const float LastShimmyDirection = ShimmyDirection;
	Velocity = FVector::ZeroVector;
	GroundSpeed = 0.0f;
	LocomotionPlayRate = 1.0f;
	bShouldMove = false;
	bIsInAir = false;
	bIsWallSliding = false;
	bIsLedgeHanging = false;
	bIsLedgeClimbing = false;
	ShimmyDirection = 0.0f;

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
	if (!YKMovement)
	{
		return;
	}

	//매달리기·올라가기는 이동 모드라 모든 화면에 복제됨
	bIsLedgeHanging = YKMovement->IsLedgeHanging();
	bIsLedgeClimbing = YKMovement->IsLedgeClimbing();

	//미끄러짐은 입력으로 계산해서, 조종하는 본인·서버는 직접 계산하고 다른 화면은 서버 복제 값을 씀
	const AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(OwnerCharacter);
	const bool bLocalOrServer = OwnerCharacter->IsLocallyControlled() || OwnerCharacter->HasAuthority();
	bIsWallSliding = bLocalOrServer ? YKMovement->IsWallSliding() : (PlayerCharacter && PlayerCharacter->IsReplicatedWallSliding());

	//벽 미끄러짐은 벽 기준으로 선택한 자세, 매달리기는 기존의 연속적인 옆 이동값을 사용한다.
	if (bIsWallSliding)
	{
		const int8 Percent = bLocalOrServer ? YKMovement->GetWallSlidePosePercent() : PlayerCharacter->GetReplicatedWallSlidePosePercent();
		const float Target = Percent / 100.0f;
		// 방향 반전은 두 손을 거친다. 전체 자세 전환 시간은 PIE 중에도 조절할 수 있다.
		const bool bChangingSide = Target * PreviousWallPose < 0.0f;
		const float NextTarget = bChangingSide ? 0.0f : Target;
		const bool bTowardsOneHand = FMath::Abs(NextTarget) > FMath::Abs(PreviousWallPose);
		const float BlendTime = bTowardsOneHand ? CVarWallEnterTime.GetValueOnGameThread() : CVarWallReturnTime.GetValueOnGameThread();
		ShimmyDirection = BlendTime > UE_SMALL_NUMBER
			? FMath::FInterpConstantTo(PreviousWallPose, NextTarget, InDeltaSeconds, 1.0f / BlendTime)
			: NextTarget;
	}
	else if (bIsLedgeHanging)
	{
		const float Side = static_cast<float>(FVector::DotProduct(Velocity, OwnerCharacter->GetActorRightVector()));
		ShimmyDirection = FMath::Clamp(Side / ShimmyFullSpeed, -1.0f, 1.0f);
	}
	else
	{
		//0으로 되돌리면 점프로 넘어가는 블렌드 동안 한 손이 두 손으로 먼저 바뀜. 다시 붙을 때는 PreviousWallPose가 0에서 시작함
		ShimmyDirection = LastShimmyDirection;
	}

	const bool bOnWall = bIsWallSliding || bIsLedgeHanging || bIsLedgeClimbing;
	if (bOnWall && !bWasOnWall)
	{
		bWallMirror = FMath::RandBool();
	}
	bWasOnWall = bOnWall;
}

