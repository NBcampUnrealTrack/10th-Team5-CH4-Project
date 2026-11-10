#include "Components/YKCharacterMovementComponent.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/YKStaminaComponent.h"
#include "Item/YKBaseWeapon.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

//달리기 입력을 이동 기록에 보존해 서버 전달과 보정 후 재실행에 사용함
class FYKSavedMove : public FSavedMove_Character
{
public:
	virtual void Clear() override
	{
		FSavedMove_Character::Clear();
		bSavedWantsToSprint = false;
		bSavedWallJump = false;
		bSavedLedgeRelease = false;
		bSavedClimbing = false;
		bSavedTurning = false;
		SavedSupport.Reset();
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return FSavedMove_Character::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0)
			| (bSavedWallJump ? FLAG_Custom_1 : 0) | (bSavedLedgeRelease ? FLAG_Custom_2 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
	{
		//누르기/떼기 경계의 이동을 합치면 입력 전환 시점이 사라지므로 분리함
		const FYKSavedMove* OtherMove = static_cast<const FYKSavedMove*>(NewMove.Get());
		return bSavedLedgeRelease == OtherMove->bSavedLedgeRelease
			&& !bSavedTurning && !OtherMove->bSavedTurning && !bSavedClimbing && !OtherMove->bSavedClimbing && !bSavedWallJump && !OtherMove->bSavedWallJump && bSavedWantsToSprint == OtherMove->bSavedWantsToSprint
			&& FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAcceleration, FNetworkPredictionData_Client_Character& ClientData) override
	{
		FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAcceleration, ClientData);
		const UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		bSavedWantsToSprint = Movement->IsSprintRequested();
		bSavedWallJump = Movement->bWallJumpRequested;
		bSavedLedgeRelease = Movement->bWantsLedgeRelease;
		bSavedClimbing = Movement->IsLedgeClimbing();
		bSavedTurning = Movement->MovementMode == MOVE_Custom && Movement->CustomMovementMode == UYKCharacterMovementComponent::LedgeCornerMode;
		if (bSavedTurning)
		{
			SavedCornerElapsed = Movement->CornerElapsed;
			SavedCornerTravel = Movement->CornerTravel;
		}
		if (bSavedClimbing)
		{
			SavedStart = Movement->ClimbStart;
			SavedEnd = Movement->ClimbEnd;
			SavedElapsed = Movement->ClimbElapsed;
			SavedSupport = Movement->ClimbSupport;
		}
	}

	virtual void PrepMoveFor(ACharacter* Character) override
	{
		FSavedMove_Character::PrepMoveFor(Character);
		UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		Movement->SetSprintRequested(bSavedWantsToSprint);
		Movement->bWallJumpRequested = bSavedWallJump;
		Movement->bWantsLedgeRelease = bSavedLedgeRelease;
		//서버 보정 뒤에도 해당 이동이 시작된 시점의 등반 경로와 진행 시간을 사용함
		if (bSavedTurning && Movement->MovementMode == MOVE_Custom && Movement->CustomMovementMode == UYKCharacterMovementComponent::LedgeCornerMode)
		{
			Movement->CornerElapsed = SavedCornerElapsed;
			Movement->CornerTravel = SavedCornerTravel;
		}
		if (bSavedClimbing && Movement->IsLedgeClimbing())
		{
			Movement->ClimbStart = SavedStart;
			Movement->ClimbEnd = SavedEnd;
			Movement->ClimbElapsed = SavedElapsed;
			Movement->ClimbSupport = SavedSupport;
		}
	}

private:
	bool bSavedWantsToSprint = false;
	bool bSavedWallJump = false;
	bool bSavedLedgeRelease = false;
	bool bSavedClimbing = false;
	bool bSavedTurning = false;
	float SavedCornerElapsed = 0.0f;
	float SavedCornerTravel = 0.0f;
	FVector SavedStart = FVector::ZeroVector;
	FVector SavedEnd = FVector::ZeroVector;
	float SavedElapsed = 0.0f;
	TWeakObjectPtr<UPrimitiveComponent> SavedSupport;
};

class FYKNetworkPredictionDataClient : public FNetworkPredictionData_Client_Character
{
public:
	explicit FYKNetworkPredictionDataClient(const UCharacterMovementComponent& Movement)
		: FNetworkPredictionData_Client_Character(Movement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override
	{
		return FSavedMovePtr(new FYKSavedMove());
	}
};

UYKCharacterMovementComponent::UYKCharacterMovementComponent()
{
	SetIsReplicatedByDefault(true);
	GravityScale = 2.0f;
	JumpZVelocity = 900.0f;
	AirControl = 1.0f;
	FallingLateralFriction = 4.0f;
}

void UYKCharacterMovementComponent::SetSprintRequested(bool bRequested)
{
	bWantsToSprint = bRequested;
}

bool UYKCharacterMovementComponent::IsSprintRequested() const
{
	return bWantsToSprint;
}

bool UYKCharacterMovementComponent::IsSprinting() const
{
	return bIsSprinting;
}

void UYKCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	SprintSpeedMultiplier = FMath::IsFinite(SprintSpeedMultiplier) ? FMath::Max(1.0f, SprintSpeedMultiplier) : 1.5f;
	SprintStaminaCostPerSecond = FMath::IsFinite(SprintStaminaCostPerSecond) ? FMath::Max(0.0f, SprintStaminaCostPerSecond) : 100.0f / 4.2f;
	StaminaComponent = GetOwner()->FindComponentByClass<UYKStaminaComponent>();
	if (StaminaComponent)
	{
		//서버의 소비 상태를 먼저 갱신한 뒤 회복 여부를 판단하도록 순서를 맞춤
		StaminaComponent->AddTickPrerequisiteComponent(this);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("YKCharacterMovementComponent: StaminaComponent is missing; sprint is disabled."));
	}
}

void UYKCharacterMovementComponent::UpdateLedgeInput(const FVector2D& Axes, const FVector& CameraForward, const FVector& CameraRight)
{
	const auto InputSign = [](double Axis) { return FMath::Abs(Axis) > 0.1 ? FMath::Sign(Axis) : 0.0; };
	const FVector2D Signs(InputSign(Axes.X), InputSign(Axes.Y));
	const FVector2D PreviousSigns = HeldInputSigns;
	HeldInputSigns = Signs;
	if (Signs == PreviousSigns)
	{
		return;
	}

	//놓기를 시작한 키를 떼면 다음 턱을 다시 잡을 수 있다.
	if (FVector2D::DotProduct(Signs, ReleaseInputAxis) <= 0.0)
	{
		bWantsLedgeRelease = false;
	}
	if (!IsLedgeHanging() || !UpdatedComponent)
	{
		return;
	}

	//벽 바깥 방향에 가장 가까운 화면 방향키를 매달린 뒤 새로 누를 때만 놓는다.
	const FVector Outward = -UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const FVector2D ScreenOutward(FVector::DotProduct(CameraRight, Outward), FVector::DotProduct(CameraForward, Outward));
	const FVector2D AwayKey = FMath::Abs(ScreenOutward.X) > FMath::Abs(ScreenOutward.Y)
		? FVector2D(FMath::Sign(ScreenOutward.X), 0.0)
		: FVector2D(0.0, FMath::Sign(ScreenOutward.Y));
	if (FVector2D::DotProduct(Signs, AwayKey) > 0.0 && FVector2D::DotProduct(PreviousSigns, AwayKey) <= 0.0
		&& FVector2D::DotProduct(Axes.GetSafeNormal(), ScreenOutward) > 0.4)
	{
		ReleaseInputAxis = AwayKey;
		bWantsLedgeRelease = true;
	}
}

void UYKCharacterMovementComponent::RequestWallJump()
{
	bWallJumpRequested = IsFalling() || IsLedgeHanging();
}

FVector UYKCharacterMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	FVector Result = Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);
	if (IsFalling() && bTouchingInputWall)
	{
		Result.Z = FMath::Max(Result.Z, -static_cast<double>(WallSlideSpeed));
	}
	return Result;
}

FVector UYKCharacterMovementComponent::GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration)
{
	//벽을 향해 계속 입력하면 바깥으로 도약한 뒤 같은 벽으로 돌아올 수 있게 함
	return Super::GetAirControl(DeltaTime, bNearInputWall ? FMath::Max(TickAirControl, 0.65f) : TickAirControl, FallAcceleration);
}

void UYKCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	FHitResult WallHit;
	const bool bWasHanging = IsLedgeHanging();
	const bool bWasFalling = IsFalling();
	const float EntryVelocityZ = Velocity.Z;
	FName GrabReason;
	//매달린 상태의 점프 입력은 턱 오르기용이다. 운반 중에는 벽에서 튕기는 요청만 소비한다.
	if (bWallJumpRequested && !bWasHanging)
	{
		const AYKPlayerCharacter* Player = Cast<AYKPlayerCharacter>(CharacterOwner);
		if (Player && Player->GetCarriedItem())
		{
			bWallJumpRequested = false;
		}
	}
	const FVector Input = Acceleration.GetSafeNormal2D();
	const FVector ProbeDirection = bWasHanging ? UpdatedComponent->GetForwardVector().GetSafeNormal2D() : Input;
	bNearInputWall = FindInputWall(ProbeDirection, WallHit);
	bTouchingInputWall = bNearInputWall && WallHit.Distance <= 7.0f;
	FHitResult Top;
	if (bWasHanging)
	{
		//손을 놓는 입력 또는 사라진 발판은 낙하로, 새 점프 입력은 턱 위로 연결함
		const float InputDot = FVector::DotProduct(Input, ProbeDirection);
		const TCHAR* ReleaseReason = nullptr;
		if (!bTouchingInputWall)
		{
			ReleaseReason = TEXT("WallContactLost");
		}
		else if (bWantsLedgeRelease)
		{
			ReleaseReason = TEXT("AwayInput");
		}
		else if (!FindLedgeTop(WallHit, Top))
		{
			ReleaseReason = TEXT("TopLost");
		}

		if (ReleaseReason)
		{
			//진입 로그와 같은 로컬 플레이어에서 실제 해제를 결정한 첫 조건을 남긴다.
			if (CharacterOwner && CharacterOwner->IsLocallyControlled() && !CharacterOwner->bClientUpdating)
			{
				UE_LOG(LogTemp, Log, TEXT("[LedgeGrab] Release Reason=%s Pawn=%s ValidWall=%d WallDist=%.3f InputDot=%.3f Wall=%s Top=%s TopPenetrating=%d TopNormalZ=%.3f"),
					ReleaseReason, *GetNameSafe(CharacterOwner), bNearInputWall, WallHit.bBlockingHit ? WallHit.Distance : -1.0f,
					InputDot, *GetPathNameSafe(WallHit.GetComponent()), *GetPathNameSafe(Top.GetComponent()),
					Top.bStartPenetrating, Top.ImpactNormal.Z);
			}
			SetMovementMode(MOVE_Falling);
		}
		else if (bWallJumpRequested && CustomMovementMode == LedgeHangMode)
		{
			TryClimbLedge(WallHit, Top);
		}
	}
	//하강 중에 새로 누른 점프만 소비함. 상승하는 동안에는 같은 벽에서 재도약할 수 없음
	else if (bWallJumpRequested && bTouchingInputWall && Velocity.Z <= 0.0f)
	{
		GrabReason = TEXT("WallJumpFirst");
		const float WallJumpUpSpeed = JumpZVelocity * WallJumpUpSpeedMultiplier;
		Velocity = WallHit.ImpactNormal.GetSafeNormal2D() * WallJumpOutSpeed + FVector::UpVector * WallJumpUpSpeed;
	}
	else if (!bWantsLedgeRelease && bTouchingInputWall && Velocity.Z <= MaxGrabRiseSpeed && FindLedgeTop(WallHit, Top))
	{
		MoveUpdatedComponent(FVector::ZeroVector, (-WallHit.ImpactNormal.GetSafeNormal2D()).Rotation(), false);
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Custom, LedgeHangMode);
		GrabReason = TEXT("Hang");
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] Hang Edge=%s"), *GetNameSafe(Top.GetComponent()));
	}
	//입력한 플레이어에서 실제 판정에 쓴 충돌 결과를 기록한다. 진단용 추가 트레이스는 하지 않는다.
	if (bWasFalling && CharacterOwner && CharacterOwner->IsLocallyControlled() && !CharacterOwner->bClientUpdating)
	{
		if (GrabReason.IsNone())
		{
			if (bWantsLedgeRelease)                           { GrabReason = TEXT("ReleaseHeld"); }
			else if (Input.IsNearlyZero())                    { GrabReason = TEXT("NoInput"); }
			else if (!bNearInputWall)                         { GrabReason = TEXT("NoValidWall"); }
			else if (!bTouchingInputWall)                     { GrabReason = TEXT("WallTooFar"); }
			else if (EntryVelocityZ > MaxGrabRiseSpeed)       { GrabReason = TEXT("RisingTooFast"); }
			else if (!Top.bBlockingHit)                       { GrabReason = TEXT("TopMiss"); }
			else if (Top.bStartPenetrating)                   { GrabReason = TEXT("TopPenetrating"); }
			else if (!IsWalkable(Top))                        { GrabReason = TEXT("TopNotWalkable"); }
			else                                              { GrabReason = TEXT("TopNotJoined"); }
		}
		if (GrabReason != LastLedgeGrabReason || GrabReason == TEXT("WallJumpFirst") || GrabReason == TEXT("Hang"))
		{
			UE_LOG(LogTemp, Log, TEXT("[LedgeGrab] %s Pawn=%s Vz=%.1f MaxRise=%.1f WallDist=%.1f Wall=%s Top=%s TopNormalZ=%.2f"),
				*GrabReason.ToString(), *GetNameSafe(CharacterOwner), EntryVelocityZ, MaxGrabRiseSpeed,
				WallHit.bBlockingHit ? WallHit.Distance : -1.0f, *GetPathNameSafe(WallHit.GetComponent()),
				*GetPathNameSafe(Top.GetComponent()), Top.ImpactNormal.Z);
		}
		LastLedgeGrabReason = GrabReason;
	}
	else if (!bWasFalling)
	{
		LastLedgeGrabReason = NAME_None;
	}
	bWallJumpRequested = false;

	if (!bWantsToSprint)
	{
		bSprintRequiresRelease = false;
	}

	//입력은 예측에 사용하지만 서버에서도 같은 조건으로 달리기 가능 여부를 판정함
	bIsSprinting = CharacterOwner && CharacterOwner->GetController() && StaminaComponent
		&& bWantsToSprint && !bSprintRequiresRelease
		&& IsMovingOnGround() && !IsCrouching() && !Acceleration.IsNearlyZero()
		&& StaminaComponent->GetCurrentStamina() > 0.0f;
}

float UYKCharacterMovementComponent::GetMaxSpeed() const
{
	const float BaseSpeed = Super::GetMaxSpeed();
	if (!IsMovingOnGround())
	{
		return BaseSpeed;
	}

	const float GroundSpeed = bIsSprinting && !IsCrouching() ? BaseSpeed * SprintSpeedMultiplier : BaseSpeed;
	const AYKPlayerCharacter* Player = Cast<AYKPlayerCharacter>(CharacterOwner);
	//서버에서 복제되는 운반 대상을 기준으로 들기와 놓기 모두 같은 계산을 사용함
	const AYKBaseItem* Item = Player ? Player->GetCarriedItem() : nullptr;
	return IsValid(Item) && !Item->IsA<AYKBaseWeapon>() ? GroundSpeed * CarrySpeedMultiplier : GroundSpeed;
}

void UYKCharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!CharacterOwner || !CharacterOwner->HasAuthority() || !StaminaComponent)
	{
		return;
	}

	//이동 재실행 횟수와 무관하게 서버의 실제 경과 시간으로 한 번만 소비함
	const bool bShouldConsume = CharacterOwner->GetController() && bIsSprinting && bWantsToSprint
		&& !bSprintRequiresRelease && IsMovingOnGround() && !IsCrouching()
		&& !Acceleration.IsNearlyZero() && Velocity.SizeSquared2D() > 1.0f;
	StaminaComponent->SetStaminaConsumptionActive(bShouldConsume && SprintStaminaCostPerSecond > 0.0f);
	if (bShouldConsume)
	{
		//마지막 잔량도 소비해 0에 도달하도록 하며, 공격의 전액 지불 규칙은 유지함
		const float Cost = FMath::Min(StaminaComponent->GetCurrentStamina(), SprintStaminaCostPerSecond * DeltaTime);
		StaminaComponent->TryConsumeStamina(Cost);
		if (StaminaComponent->GetCurrentStamina() <= 0.0f)
		{
			bSprintRequiresRelease = true;
			bIsSprinting = false;
			StaminaComponent->SetStaminaConsumptionActive(false);
		}
	}
	else
	{
		bIsSprinting = false;
	}

	//고갈 판정 이후 적용해 그 프레임부터 회복을 막고, 키를 놓으면 해제함
	StaminaComponent->SetStaminaRecoveryBlocked(CharacterOwner->GetController() && bSprintRequiresRelease && bWantsToSprint);
}

void UYKCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWallJumpRequested = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bWantsLedgeRelease = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
}

FNetworkPredictionData_Client* UYKCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UYKCharacterMovementComponent* MutableThis = const_cast<UYKCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FYKNetworkPredictionDataClient(*this);
	}
	return ClientPredictionData;
}

bool UYKCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	//과거 이동의 재실행이 현재 키 상태와 서버에서 받은 고갈 제한을 덮어쓰지 않게 함
	const bool bCurrentSprintRequest = bWantsToSprint;
	const bool bPendingWallJump = bWallJumpRequested;
	const bool bCurrentLedgeRelease = bWantsLedgeRelease;
	const bool bCurrentRequiresRelease = bSprintRequiresRelease;
	const bool bReplayedMoves = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bCurrentSprintRequest;
	bWallJumpRequested = bPendingWallJump;
	bWantsLedgeRelease = bCurrentLedgeRelease;
	bSprintRequiresRelease = bCurrentRequiresRelease;
	return bReplayedMoves;
}

void UYKCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bSprintRequiresRelease, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bIsSprinting, COND_SkipOwner);
}
