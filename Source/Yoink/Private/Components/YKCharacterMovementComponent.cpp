#include "Components/YKCharacterMovementComponent.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKStaminaComponent.h"
#include "Core/YKDataTables.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Item/YKBaseItem.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/CoreNet.h"

DEFINE_LOG_CATEGORY_STATIC(LogYKLedgeGrab, Log, All);
DEFINE_LOG_CATEGORY_STATIC(LogYKWallSlide, Warning, All);

namespace
{
	constexpr double LedgeInputDeadZone = 0.1;

	//기준은 캐릭터 발밑 속도 게이지의 꼭대기(빈손 달리기 최고 속도)에 대한 비율
	TAutoConsoleVariable<float> CVarWallEnterRatio(TEXT("yk.WallSlide.EnterRatio"), 0.5f,
		TEXT("Speed gauge ratio of wall lateral speed to switch to a one-hand pose."));
	TAutoConsoleVariable<float> CVarWallReturnRatio(TEXT("yk.WallSlide.ReturnRatio"), 0.4f,
		TEXT("Speed gauge ratio of wall lateral speed to return to two hands (clamped below EnterRatio)."));

	//음수이면 캐릭터 스탯의 운반 벽점프 설정을 사용함
	TAutoConsoleVariable<float> CVarWallJumpCarryMinHeightRatio(TEXT("yk.WallJump.CarryMinHeightRatio"), -1.0f,
		TEXT("Minimum carried wall jump height relative to empty hands. Negative uses character stats."));
	TAutoConsoleVariable<float> CVarWallJumpCarryFullWeight(TEXT("yk.WallJump.CarryFullWeight"), -1.0f,
		TEXT("Carried weight at minimum wall jump height. Negative uses character stats."));
}

//달리기·벽점프·손 놓기 입력과 등반 상태를 이동 기록에 보존함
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
		bSavedWantsToDash = false;
		SavedDashTimeRemaining = 0.0f;
		SavedDashDirection = FVector::ZeroVector;
		SavedSupport.Reset();
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return FSavedMove_Character::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0)
			| (bSavedWallJump ? FLAG_Custom_1 : 0) | (bSavedLedgeRelease ? FLAG_Custom_2 : 0)
			| (bSavedWantsToDash ? FLAG_Custom_3 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
	{
		//누르기/떼기 경계의 이동을 합치면 입력 전환 시점이 사라지므로 분리함
		const FYKSavedMove* OtherMove = static_cast<const FYKSavedMove*>(NewMove.Get());
		return bSavedLedgeRelease == OtherMove->bSavedLedgeRelease
			&& !bSavedTurning && !OtherMove->bSavedTurning
			&& !bSavedClimbing && !OtherMove->bSavedClimbing
			&& !bSavedWallJump && !OtherMove->bSavedWallJump
			&& !bSavedWantsToDash && !OtherMove->bSavedWantsToDash
			&& SavedDashTimeRemaining <= 0.0f && OtherMove->SavedDashTimeRemaining <= 0.0f
			&& bSavedWantsToSprint == OtherMove->bSavedWantsToSprint
			&& FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAcceleration, FNetworkPredictionData_Client_Character& ClientData) override
	{
		FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAcceleration, ClientData);
		const UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		bSavedWantsToSprint = Movement->IsSprintRequested();
		bSavedWallJump = Movement->bWallJumpRequested;
		bSavedLedgeRelease = Movement->bWantsLedgeRelease;
		bSavedWantsToDash = Movement->bWantsToDash;
		SavedDashTimeRemaining = Movement->DashTimeRemaining;
		SavedDashDirection = Movement->DashDirection;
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
		//재실행할 때 이 이동이 시작된 시점의 대시 진행 상태로 되돌림
		Movement->bWantsToDash = bSavedWantsToDash;
		Movement->DashTimeRemaining = SavedDashTimeRemaining;
		Movement->DashDirection = SavedDashDirection;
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
	bool bSavedWantsToDash = false;
	float SavedDashTimeRemaining = 0.0f;
	FVector SavedDashDirection = FVector::ZeroVector;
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

void FYKMoveResponseData::ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment)
{
	FCharacterMoveResponseDataContainer::ServerFillResponseData(CharacterMovement, PendingAdjustment);
	const UYKCharacterMovementComponent& Movement = static_cast<const UYKCharacterMovementComponent&>(CharacterMovement);
	//보정 시점에 서버가 진행 중인 경로와 경과 시간을 그대로 전달함
	bHasClimbPath = IsCorrection() && Movement.IsLedgeClimbing();
	if (bHasClimbPath)
	{
		ClimbStart = Movement.ClimbStart;
		ClimbEnd = Movement.ClimbEnd;
		ClimbElapsed = Movement.ClimbElapsed;
		ClimbSupport = Movement.ClimbSupport;
	}
}

bool FYKMoveResponseData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap)
{
	bool bSuccess = FCharacterMoveResponseDataContainer::Serialize(CharacterMovement, Ar, PackageMap);
	if (!IsCorrection())
	{
		if (Ar.IsLoading())
		{
			bHasClimbPath = false;
		}
		return bSuccess;
	}

	Ar.SerializeBits(&bHasClimbPath, 1);
	if (bHasClimbPath)
	{
		//등반 중 보정에서만 보내므로 양자화하지 않고 원래 정밀도로 보냄
		Ar << ClimbStart;
		Ar << ClimbEnd;
		Ar << ClimbElapsed;
		//레벨에 배치된 발판은 이름으로 찾을 수 있다. 찾지 못하면 비워 두고 등반을 낙하로 끝냄
		UObject* Support = ClimbSupport.Get();
		if (PackageMap)
		{
			PackageMap->SerializeObject(Ar, UPrimitiveComponent::StaticClass(), Support);
		}
		if (Ar.IsLoading())
		{
			ClimbSupport = Cast<UPrimitiveComponent>(Support);
		}
	}
	return bSuccess && !Ar.IsError();
}

void UYKCharacterMovementComponent::ApplyCharacterStats(const FYKCharacterStatsRow& Stats)
{
	MaxWalkSpeed = Stats.MaxWalkSpeed;
	JumpZVelocity = Stats.JumpZVelocity;
	GravityScale = Stats.GravityScale;
	AirControl = Stats.AirControl;
	FallingLateralFriction = Stats.FallingLateralFriction;
	SprintSpeedMultiplier = Stats.SprintSpeedMultiplier;
	SprintStaminaCostPerSecond = Stats.SprintStaminaCostPerSecond;
	CarrySprintStaminaPerWeight = Stats.CarrySprintStaminaPerWeight;
	WallSlideSpeed = Stats.WallSlideSpeed;
	WallJumpOutSpeed = Stats.WallJumpOutSpeed;
	WallJumpUpSpeedMultiplier = Stats.WallJumpUpSpeedMultiplier;
	WallJumpCarryMinHeightRatio = Stats.WallJumpCarryMinHeightRatio;
	WallJumpCarryFullWeight = Stats.WallJumpCarryFullWeight;
	LedgeShimmySpeed = Stats.LedgeShimmySpeed;
	LedgeClimbDuration = Stats.LedgeClimbDuration;
	LedgeHangTopOffset = Stats.LedgeHangTopOffset;
	LedgeClimbLiftStart = Stats.LedgeClimbLiftStart;
	LedgeClimbLiftEnd = Stats.LedgeClimbLiftEnd;
	DashSpeed = Stats.DashSpeed;
	DashDuration = Stats.DashDuration;
	DashStaminaCostRatio = Stats.DashStaminaCostRatio;
	DashRecoveryMultiplier = Stats.DashRecoveryMultiplier;
	DashRecoverySeconds = Stats.DashRecoverySeconds;
	DashCarryDistanceScale = Stats.DashCarryDistanceScale;
}

UYKCharacterMovementComponent::UYKCharacterMovementComponent()
{
	SetIsReplicatedByDefault(true);
	SetMoveResponseDataContainer(YKMoveResponseData);
	//DT_CharacterStats가 없을 때 쓰는 기본값임. 실제 값은 ApplyCharacterStats에서 DT 값으로 덮어씀
	GravityScale = 2.0f;
	JumpZVelocity = 900.0f;
	AirControl = 1.0f;
	FallingLateralFriction = 4.0f;
	WallJumpCarryMinHeightRatio = 0.4f;
	WallJumpCarryFullWeight = 60.0f;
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

void UYKCharacterMovementComponent::ApplyMoveSpeedBuff(float Multiplier, float Duration)
{

	// 서버에서만 버프를 적용함
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}

	// 잘못된 입력 방지
	if (!FMath::IsFinite(Multiplier) ||
		!FMath::IsFinite(Duration) ||
		Multiplier <= 1.0f ||
		Duration <= 0.0f)
	{
		return;
	}

	// 기존 버프 타이머가 있다면 초기화
	GetWorld()->GetTimerManager().ClearTimer(MoveSpeedBuffTimerHandle);

	// 이동 속도 배율 적용
	MoveSpeedBuffMultiplier = Multiplier;

	// 지속시간이 끝나면 버프 종료
	GetWorld()->GetTimerManager().SetTimer(
		MoveSpeedBuffTimerHandle,
		this,
		&UYKCharacterMovementComponent::EndMoveSpeedBuff,
		Duration,
		false
	);

	UE_LOG(LogTemp, Log,
		TEXT("[MoveSpeedBuff] Applied: %.2fx for %.1f seconds"),
		MoveSpeedBuffMultiplier,
		Duration);
}

void UYKCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	SprintSpeedMultiplier = FMath::IsFinite(SprintSpeedMultiplier) ? FMath::Max(1.0f, SprintSpeedMultiplier) : 1.5f;
	SprintStaminaCostPerSecond = FMath::IsFinite(SprintStaminaCostPerSecond) ? FMath::Max(0.0f, SprintStaminaCostPerSecond) : 100.0f / 4.2f;
	CarryComponent = GetOwner()->FindComponentByClass<UYKCarryComponent>();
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

float UYKCharacterMovementComponent::GetDashStaminaCost() const
{
	return StaminaComponent ? StaminaComponent->GetMaxStamina() * DashStaminaCostRatio : 0.0f;
}

bool UYKCharacterMovementComponent::GetWallAxes(FVector& OutWallIn, FVector& OutWallRight) const
{
	if (IsLedgeHanging() && UpdatedComponent)
	{
		OutWallIn = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
		OutWallRight = UpdatedComponent->GetRightVector().GetSafeNormal2D();
		return true;
	}
	if (IsFalling() && bTouchingInputWall && !WallRight.IsNearlyZero())
	{
		OutWallRight = WallRight;
		OutWallIn = FVector::CrossProduct(WallRight, FVector::UpVector).GetSafeNormal2D();
		return true;
	}
	return false;
}

void UYKCharacterMovementComponent::UpdateLedgeInput(const FVector2D& Axes, const FVector& CameraForward, const FVector& CameraRight)
{
	const auto InputSign = [](double Axis) { return FMath::Abs(Axis) > LedgeInputDeadZone ? FMath::Sign(Axis) : 0.0; };
	const FVector2D Signs(InputSign(Axes.X), InputSign(Axes.Y));
	const FVector2D PreviousSigns = HeldInputSigns;
	HeldInputSigns = Signs;
	if (Signs == PreviousSigns)
	{
		return;
	}

	//벽 바깥으로 미는 입력을 뗐을 때만 다음 턱을 다시 잡을 수 있다.
	const FVector WorldInput = (CameraForward.GetSafeNormal2D() * Axes.Y + CameraRight.GetSafeNormal2D() * Axes.X).GetSafeNormal2D();
	const FVector Outward = UpdatedComponent ? -UpdatedComponent->GetForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
	const bool bAwayInput = !WorldInput.IsNearlyZero() && FVector::DotProduct(WorldInput, Outward) > LedgeReleaseMinDot;
	const bool bWasAwayInput = ReleaseInputAxis.X > 0.0;
	ReleaseInputAxis.X = bAwayInput ? 1.0 : 0.0;
	if (!bAwayInput)
	{
		bWantsLedgeRelease = false;
	}
	//키 조합이나 카메라 각도와 상관없이, 실제 이동 방향이 벽 바깥쪽일 때 새로 누른 경우에만 놓는다.
	if (IsLedgeHanging() && bAwayInput && !bWasAwayInput)
	{
		bWantsLedgeRelease = true;
	}
}

void UYKCharacterMovementComponent::RequestWallJump()
{
	bWallJumpRequested = IsFalling() || IsLedgeHanging();
}

void UYKCharacterMovementComponent::RequestDash()
{
	//기절·빙결처럼 이동이 꺼진 동안 누른 대시는 버림
	//남겨 두면 이동이 꺼진 동안은 대시 처리가 돌지 않아 요청이 쌓여 있다가, 상태가 풀리는 순간 늦게 나감
	if (MovementMode == MOVE_None)
	{
		return;
	}
	bWantsToDash = true;
}

void UYKCharacterMovementComponent::StopDash()
{
	if (!IsDashing())
	{
		return;
	}
	DashTimeRemaining = 0.0f;
	Velocity.X = 0.0;
	Velocity.Y = 0.0;
}

bool UYKCharacterMovementComponent::TryStartDash()
{
	//땅과 공중에서만 대시함. 매달리기·오르기(커스텀 이동)와 상태이상(이동 꺼짐) 중에는 안 됨
	if (IsDashing() || !UpdatedComponent || !CharacterOwner || !(IsMovingOnGround() || IsFalling()) || !StaminaComponent)
	{
		return false;
	}
	//곰덫에 묶여 있으면 대시로 빠져나가지 못함
	if (const AYKPlayerCharacter* TrapCharacter = Cast<AYKPlayerCharacter>(CharacterOwner); TrapCharacter && TrapCharacter->IsTrapRooted())
	{
		return false;
	}

	//클라이언트가 지난 이동을 다시 실행할 때는 이미 서버가 스태미나를 깎은 뒤라, 처음 실행 때 통과한 대시를 그대로 다시 함
	const bool bReplaying = CharacterOwner->bClientUpdating;
	const float Cost = StaminaComponent->GetMaxStamina() * DashStaminaCostRatio;
	if (!bReplaying && StaminaComponent->GetCurrentStamina() < Cost)
	{
		return false;
	}

	//입력 방향으로, 입력이 없으면 바라보는 방향으로 나감
	const FVector InputDirection = Acceleration.GetSafeNormal2D();
	DashDirection = InputDirection.IsNearlyZero() ? UpdatedComponent->GetForwardVector().GetSafeNormal2D() : InputDirection;
	const int32 CarriedCount = CarryComponent ? CarryComponent->GetCarriedItems().Num() : 0;
	//든 개수에 비례해 거리를 줄임. 최대 개수를 들면 DashCarryDistanceScale 배가 됨
	const int32 MaxCarryCount = CarryComponent ? FMath::Max(1, CarryComponent->GetMaxCarryCount()) : 1;
	const float CarryRatio = FMath::Clamp(static_cast<float>(CarriedCount) / MaxCarryCount, 0.0f, 1.0f);
	DashTimeRemaining = DashDuration * FMath::Lerp(1.0f, DashCarryDistanceScale, CarryRatio);
	if (DashTimeRemaining <= 0.0f)
	{
		return false;
	}

	if (CharacterOwner->HasAuthority())
	{
		StaminaComponent->TryConsumeStamina(Cost);
		StaminaComponent->ApplyTimedRecoveryMultiplier(DashRecoveryMultiplier, DashRecoverySeconds);
	}
	if (!bReplaying)
	{
		if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(CharacterOwner))
		{
			PlayerCharacter->HandleDashStarted();
		}
	}
	return true;
}

void UYKCharacterMovementComponent::UpdateDash(float DeltaSeconds)
{
	if (bWantsToDash)
	{
		bWantsToDash = false;
		TryStartDash();
	}
	if (!IsDashing())
	{
		return;
	}

	//기절(이동 꺼짐)이나 매달리기로 바뀌면 대시를 끝냄
	if (!(IsMovingOnGround() || IsFalling()))
	{
		DashTimeRemaining = 0.0f;
		return;
	}

	//박치기 판정은 서버에서 이동 한 번마다 함. 서버는 클라이언트가 보낸 이동을 한 틱에 몰아서 처리해서,
	//틱마다 한 번 검사하면 부딪힌 순간을 놓침
	if (CharacterOwner && CharacterOwner->HasAuthority())
	{
		if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(CharacterOwner))
		{
			PlayerCharacter->CheckDashContact(DashDirection);
		}
		if (!IsDashing())
		{
			return;
		}
	}

	DashTimeRemaining = FMath::Max(0.0f, DashTimeRemaining - DeltaSeconds);
	if (IsDashing())
	{
		//입력과 상관없이 정한 방향으로 같은 속도를 유지함. 공중에서는 높이를 유지함
		Acceleration = DashDirection * GetMaxAcceleration();
		Velocity = DashDirection * DashSpeed;
	}
	else
	{
		//끝나는 순간 평소 최고 속도로 줄여 미끄러지듯 멀리 가지 않게 함
		Velocity = DashDirection * FMath::Min(DashSpeed, GetMaxSpeed());
	}
}

FVector UYKCharacterMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	//공중 대시 중에는 중력·공기 저항 없이 수평으로만 나감
	if (IsDashing())
	{
		return DashDirection * DashSpeed;
	}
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
	return Super::GetAirControl(DeltaTime, bNearInputWall ? FMath::Max(TickAirControl, MinAirControlNearWall) : TickAirControl, FallAcceleration);
}

//이번 이동의 시작 상태와 충돌 결과를 판정과 진단에 함께 사용함
struct UYKCharacterMovementComponent::FLedgeMove
{
	bool bWasHanging;
	bool bWasFalling;
	float EntryVelocityZ;
	FVector Input;
	FVector ProbeDirection;
	FHitResult WallHit;
	FHitResult Top;
	FName GrabReason;
};

void UYKCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	//이동이 꺼진 동안은 대시 처리가 돌지 않아, 남은 대시가 상태가 풀린 뒤 이어서 나가던 문제를 막음
	if (MovementMode == MOVE_None)
	{
		DashTimeRemaining = 0.0f;
		bWantsToDash = false;
	}
}

void UYKCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	UpdateWallAndLedgeMovement();
	UpdateDash(DeltaSeconds);
	UpdateSprintState();
}

void UYKCharacterMovementComponent::UpdateCharacterStateAfterMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateAfterMovement(DeltaSeconds);
	if (!CharacterOwner || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}

	const bool bSliding = IsWallSliding();
	const double SideSpeed = FVector::DotProduct(Velocity, WallRight);
	//발밑 속도 게이지와 같은 꼭대기 속도. 게이지가 EnterRatio만큼 차면 한 손, ReturnRatio 아래로 내려가면 두 손
	const double GaugeTopSpeed = FMath::Max(MaxWalkSpeed * SprintSpeedMultiplier, 1.0f);
	const double EnterSpeed = FMath::Max(1.0, GaugeTopSpeed * CVarWallEnterRatio.GetValueOnGameThread());
	const double ReturnSpeed = FMath::Clamp<double>(GaugeTopSpeed * CVarWallReturnRatio.GetValueOnGameThread(), 0.0, EnterSpeed - 1.0);
	const int8 PreviousSide = WallSlideSide;
	//진입과 해제 속도를 분리한다. 반대로 움직이면 기존 팔을 유지하지 않는다.
	if (!bSliding)
	{
		WallSlideSide = 0;
	}
	else if (FMath::Abs(SideSpeed) >= EnterSpeed)
	{
		WallSlideSide = SideSpeed > 0.0 ? 1 : -1;
	}
	else if (SideSpeed * WallSlideSide <= ReturnSpeed)
	{
		WallSlideSide = 0;
	}
	//속도로 섞지 않고 한 손/두 손을 정함. 자세가 바뀌는 속도는 애님 인스턴스의 EnterTime·ReturnTime이 맡음
	WallSlidePosePercent = static_cast<int8>(WallSlideSide * 100);
	if (PreviousSide != WallSlideSide)
	{
		UE_LOG(LogYKWallSlide, Log, TEXT("%s Role=%d Contact=%d Sliding=%d SideSpeed=%.1f Pose=%d"),
			*GetNameSafe(CharacterOwner), static_cast<int32>(CharacterOwner->GetLocalRole()), bTouchingInputWall, bSliding, SideSpeed, WallSlideSide);
	}
	if (CharacterOwner->HasAuthority())
	{
		if (AYKPlayerCharacter* Player = Cast<AYKPlayerCharacter>(CharacterOwner))
		{
			Player->SetReplicatedWallSliding(bSliding, WallSlidePosePercent);
		}
	}
}

void UYKCharacterMovementComponent::UpdateWallAndLedgeMovement()
{
	FLedgeMove Move{};
	Move.bWasHanging = IsLedgeHanging();
	Move.bWasFalling = IsFalling();
	Move.EntryVelocityZ = Velocity.Z;
	UpdateWallContact(Move);
	if (Move.bWasHanging)
	{
		UpdateHanging(Move);
	}
	else
	{
		TryWallJumpOrGrab(Move);
	}
	LogLedgeGrab(Move);
	bWallJumpRequested = false;
}

void UYKCharacterMovementComponent::UpdateWallContact(FLedgeMove& Move)
{
	Move.Input = Acceleration.GetSafeNormal2D();
	Move.ProbeDirection = Move.bWasHanging ? UpdatedComponent->GetForwardVector().GetSafeNormal2D() : Move.Input;
	bNearInputWall = FindInputWall(Move.ProbeDirection, Move.WallHit);
	//비스듬히 눌러도 입력에 벽 쪽 성분이 있으면 그 벽을 정면으로 다시 재서 붙기·턱 검사를 키 조합과 무관하게 함
	if (bNearInputWall && !Move.bWasHanging)
	{
		const FVector WallInward = -Move.WallHit.ImpactNormal.GetSafeNormal2D();
		FHitResult StraightHit;
		if (FindInputWall(WallInward, StraightHit))
		{
			Move.ProbeDirection = WallInward;
			Move.WallHit = StraightHit;
		}
	}
	const bool bPreviousContact = bTouchingInputWall;
	//비스듬히 누르면 누른 방향으로 잰 거리가 실제보다 길어지므로 벽까지의 수직 거리로 붙음을 판정함
	const float FacingDot = FMath::Abs(FVector::DotProduct(Move.ProbeDirection, Move.WallHit.ImpactNormal.GetSafeNormal2D()));
	bTouchingInputWall = bNearInputWall && Move.WallHit.Distance * FacingDot <= WallContactDistance;
	//벽을 정면으로 볼 때의 오른쪽 축. 낙하 속도와 캐릭터 회전에 영향받지 않는다.
	WallRight = bTouchingInputWall
		? FVector::CrossProduct(Move.WallHit.ImpactNormal.GetSafeNormal2D(), FVector::UpVector)
		: FVector::ZeroVector;
	if (bPreviousContact != bTouchingInputWall)
	{
		UE_LOG(LogYKWallSlide, Log, TEXT("%s Role=%d Contact=%d NearWall=%d HasProbeDirection=%d HitDistance=%.1f Falling=%d Vz=%.1f"),
			*GetNameSafe(CharacterOwner), static_cast<int32>(CharacterOwner->GetLocalRole()), bTouchingInputWall, bNearInputWall,
			!Move.ProbeDirection.IsNearlyZero(), bNearInputWall ? Move.WallHit.Distance : -1.0f, IsFalling(), Velocity.Z);
	}
}

void UYKCharacterMovementComponent::UpdateHanging(FLedgeMove& Move)
{
	//손을 놓는 입력 또는 사라진 발판은 낙하로, 새 점프 입력은 턱 위로 연결함
	const TCHAR* ReleaseReason = nullptr;
	if (!bTouchingInputWall)
	{
		ReleaseReason = TEXT("WallContactLost");
	}
	else if (bWantsLedgeRelease)
	{
		ReleaseReason = TEXT("AwayInput");
	}
	else if (!FindLedgeTop(Move.WallHit, Move.Top))
	{
		ReleaseReason = TEXT("TopLost");
	}

	if (ReleaseReason)
	{
		LogLedgeRelease(Move, ReleaseReason);
		SetMovementMode(MOVE_Falling);
	}
	else if (bWallJumpRequested && CustomMovementMode == LedgeHangMode)
	{
		TryClimbLedge(Move.WallHit, Move.Top);
	}
}

void UYKCharacterMovementComponent::LogLedgeRelease(const FLedgeMove& Move, const TCHAR* ReleaseReason) const
{
	if (CharacterOwner && CharacterOwner->IsLocallyControlled() && !CharacterOwner->bClientUpdating)
	{
		const float InputDot = FVector::DotProduct(Move.Input, Move.ProbeDirection);
		UE_LOG(LogTemp, Log, TEXT("[LedgeGrab] Release Reason=%s Pawn=%s ValidWall=%d WallDist=%.3f InputDot=%.3f Wall=%s Top=%s TopPenetrating=%d TopNormalZ=%.3f"),
			ReleaseReason, *GetNameSafe(CharacterOwner), bNearInputWall, Move.WallHit.bBlockingHit ? Move.WallHit.Distance : -1.0f,
			InputDot, *GetPathNameSafe(Move.WallHit.GetComponent()), *GetPathNameSafe(Move.Top.GetComponent()),
			Move.Top.bStartPenetrating, Move.Top.ImpactNormal.Z);
	}
}

void UYKCharacterMovementComponent::TryWallJumpOrGrab(FLedgeMove& Move)
{
	//하강 중에 새로 누른 점프만 소비함. 상승하는 동안에는 같은 벽에서 재도약할 수 없음
	if (bWallJumpRequested && bTouchingInputWall && Velocity.Z <= 0.0f)
	{
		Move.GrabReason = TEXT("WallJumpFirst");
		const float MinHeightOverride = CVarWallJumpCarryMinHeightRatio.GetValueOnGameThread();
		const float FullWeightOverride = CVarWallJumpCarryFullWeight.GetValueOnGameThread();
		const float MinHeightRatio = FMath::Clamp(MinHeightOverride >= 0.0f ? MinHeightOverride : WallJumpCarryMinHeightRatio, 0.1f, 1.0f);
		const float FullWeight = FMath::Max(1.0f, FullWeightOverride >= 0.0f ? FullWeightOverride : WallJumpCarryFullWeight);
		const int32 CarriedWeight = CarryComponent ? CarryComponent->GetCarriedWeight() : 0;
		const float WeightRatio = FMath::Clamp(CarriedWeight / FullWeight, 0.0f, 1.0f);
		//높이는 초기 속도의 제곱에 비례하므로 목표 높이 비율의 제곱근을 두 방향에 적용함
		const float SpeedScale = FMath::Sqrt(FMath::Lerp(1.0f, MinHeightRatio, WeightRatio));
		const float WallJumpUpSpeed = JumpZVelocity * WallJumpUpSpeedMultiplier;
		Velocity = Move.WallHit.ImpactNormal.GetSafeNormal2D() * (WallJumpOutSpeed * SpeedScale)
			+ FVector::UpVector * (WallJumpUpSpeed * SpeedScale);
	}
	else if (!bWantsLedgeRelease && bTouchingInputWall && Velocity.Z <= MaxGrabRiseSpeed && FindLedgeTop(Move.WallHit, Move.Top))
	{
		const FRotator HangRotation = (-Move.WallHit.ImpactNormal.GetSafeNormal2D()).Rotation();
		MoveUpdatedComponent(FVector::ZeroVector, HangRotation, false);
		//잡는 높이를 매번 같게 맞춰 손이 턱에 닿게 함. 막히면 막힌 곳까지만 움직임
		const float SnapZ = Move.Top.ImpactPoint.Z - LedgeHangTopOffset - UpdatedComponent->GetComponentLocation().Z;
		FHitResult SnapHit;
		MoveUpdatedComponent(FVector::UpVector * SnapZ, HangRotation, true, &SnapHit);
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Custom, LedgeHangMode);
		Move.GrabReason = TEXT("Hang");
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] Hang Edge=%s"), *GetNameSafe(Move.Top.GetComponent()));
	}
}

void UYKCharacterMovementComponent::LogLedgeGrab(const FLedgeMove& Move)
{
	//입력한 플레이어에서 실제 판정에 쓴 충돌 결과를 기록한다. 진단용 추가 트레이스는 하지 않는다.
	if (Move.bWasFalling && CharacterOwner && CharacterOwner->IsLocallyControlled() && !CharacterOwner->bClientUpdating)
	{
		FName GrabReason = Move.GrabReason;
		if (GrabReason.IsNone())
		{
			if (bWantsLedgeRelease)                           { GrabReason = TEXT("ReleaseHeld"); }
			else if (Move.Input.IsNearlyZero())               { GrabReason = TEXT("NoInput"); }
			else if (!bNearInputWall)                         { GrabReason = TEXT("NoValidWall"); }
			else if (!bTouchingInputWall)                     { GrabReason = TEXT("WallTooFar"); }
			else if (Move.EntryVelocityZ > MaxGrabRiseSpeed)  { GrabReason = TEXT("RisingTooFast"); }
			else if (!Move.Top.bBlockingHit)                  { GrabReason = TEXT("TopMiss"); }
			else if (Move.Top.bStartPenetrating)              { GrabReason = TEXT("TopPenetrating"); }
			else if (!IsWalkable(Move.Top))                   { GrabReason = TEXT("TopNotWalkable"); }
			else                                              { GrabReason = TEXT("TopNotJoined"); }
		}
		const bool bAction = GrabReason == TEXT("WallJumpFirst") || GrabReason == TEXT("Hang");
		if (bAction || (GrabReason != LastLedgeGrabReason && UE_LOG_ACTIVE(LogYKLedgeGrab, Verbose)))
		{
			UE_LOG(LogTemp, Log, TEXT("[LedgeGrab] %s Pawn=%s Vz=%.1f MaxRise=%.1f WallDist=%.1f Wall=%s Top=%s TopNormalZ=%.2f"),
				*GrabReason.ToString(), *GetNameSafe(CharacterOwner), Move.EntryVelocityZ, MaxGrabRiseSpeed,
				Move.WallHit.bBlockingHit ? Move.WallHit.Distance : -1.0f, *GetPathNameSafe(Move.WallHit.GetComponent()),
				*GetPathNameSafe(Move.Top.GetComponent()), Move.Top.ImpactNormal.Z);
		}
		LastLedgeGrabReason = GrabReason;
	}
	else if (!Move.bWasFalling)
	{
		LastLedgeGrabReason = NAME_None;
	}
}

void UYKCharacterMovementComponent::UpdateSprintState()
{
	//키를 떼거나, 고갈 뒤 키를 누른 채 아이템 등으로 스태미나가 회복되면 다시 달릴 수 있게 함
	//고갈 상태에서 키를 누르고 있는 동안은 회복이 막혀 있어 잔량이 0보다 크면 외부 회복으로 봄
	if (!bWantsToSprint || (bSprintRequiresRelease && StaminaComponent && StaminaComponent->GetCurrentStamina() > 0.0f))
	{
		bSprintRequiresRelease = false;
	}

	//입력은 예측에 사용하지만 서버에서도 같은 조건으로 달리기 가능 여부를 판정함
	bIsSprinting = CharacterOwner && CharacterOwner->GetController() && StaminaComponent
		&& bWantsToSprint && !bSprintRequiresRelease
		&& IsMovingOnGround() && !IsCrouching() && !Acceleration.IsNearlyZero()
		&& StaminaComponent->GetCurrentStamina() > 0.0f;
}

void UYKCharacterMovementComponent::EndMoveSpeedBuff()
{
	if (!CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return;
	}

	MoveSpeedBuffMultiplier = 1.0f;

	UE_LOG(LogTemp, Log, TEXT("[MoveSpeedBuff] Ended"));
}

void UYKCharacterMovementComponent::UpdateBasedMovement(float DeltaSeconds)
{
	//밟고 있던 아이템을 주우면 클라이언트는 아직 그 아이템을 발판으로 알고 있어, 아이템이 세워지며 머리로 옮겨진 만큼
	//캐릭터 위치와 시점을 같이 옮겨 카메라가 튐. 복제 순서와 상관없이 막도록 발판이 아이템이면 따라가지 않음
	//다른 발판은 엔진 기본 동작을 따름
	const UPrimitiveComponent* Base = GetMovementBase();
	if (Base && Base->GetOwner() && Base->GetOwner()->IsA<AYKBaseItem>())
	{
		return;
	}
	Super::UpdateBasedMovement(DeltaSeconds);
}

float UYKCharacterMovementComponent::GetMaxSpeed() const
{
	const float BaseSpeed = Super::GetMaxSpeed();
	if (IsDashing())
	{
		return DashSpeed;
	}
	//덫 효과는 땅·공중 모두에 적용함. 곰덫이면 0이라 제자리에 묶임
	const AYKPlayerCharacter* TrapCharacter = Cast<AYKPlayerCharacter>(CharacterOwner);
	const float TrapMultiplier = TrapCharacter ? TrapCharacter->GetTrapSpeedMultiplier() : 1.0f;
	if (!IsMovingOnGround())
	{
		return BaseSpeed * TrapMultiplier;
	}

	// 달리기 속도
	const float SprintMultiplier =
		bIsSprinting && !IsCrouching()
		? SprintSpeedMultiplier
		: 1.0f;

	// 아이템 운반 속도 페널티
	const float CarryMultiplier =
		CarryComponent
		? CarryComponent->GetGroundSpeedMultiplier()
		: 1.0f;

	// 이동 속도 버프
	const float BuffMultiplier = MoveSpeedBuffMultiplier;

	//전신 공격 모션 중에는 무거운 무기를 돌리듯 느리게 움직임
	const AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(CharacterOwner);
	const float AttackMultiplier = PlayerCharacter && PlayerCharacter->IsAttackMoveLocked()
		? PlayerCharacter->GetFullBodyAttackMoveSpeedMultiplier() : 1.0f;

	return BaseSpeed * SprintMultiplier * CarryMultiplier * BuffMultiplier * AttackMultiplier * TrapMultiplier;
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
		//물건을 들고 있으면 무게(무기 제외)에 비례해 더 빨리 닳음
		const int32 CarriedWeight = CarryComponent ? CarryComponent->GetCarriedWeight() : 0;
		const float CarryCostScale = 1.0f + FMath::Max(0.0f, CarrySprintStaminaPerWeight) * CarriedWeight;
		const float Cost = FMath::Min(StaminaComponent->GetCurrentStamina(), SprintStaminaCostPerSecond * CarryCostScale * DeltaTime);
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
	bWantsToDash = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0;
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
	const bool bPendingDash = bWantsToDash;
	const bool bReplayedMoves = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bCurrentSprintRequest;
	bWallJumpRequested = bPendingWallJump;
	bWantsLedgeRelease = bCurrentLedgeRelease;
	bSprintRequiresRelease = bCurrentRequiresRelease;
	bWantsToDash = bPendingDash;
	return bReplayedMoves;
}

void UYKCharacterMovementComponent::ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse)
{
	Super::ClientHandleMoveResponse(MoveResponse);

	//클라이언트가 등반에 실패했는데 서버만 등반을 시작했으면, 보정으로 등반 모드만 받고 경로는 이전 값이 남는다.
	//보정이 실제로 적용된 경우에만 서버 경로로 바꿔, 이후 이동 재실행이 같은 경로를 이어가게 함
	const FYKMoveResponseData& Response = static_cast<const FYKMoveResponseData&>(MoveResponse);
	const FNetworkPredictionData_Client_Character* ClientData = GetPredictionData_Client_Character();
	if (!MoveResponse.IsCorrection() || !Response.bHasClimbPath || !IsLedgeClimbing() || !ClientData
		|| !ClientData->LastAckedMove.IsValid() || ClientData->LastAckedMove->TimeStamp != MoveResponse.ClientAdjustment.TimeStamp)
	{
		return;
	}
	ClimbStart = Response.ClimbStart;
	ClimbEnd = Response.ClimbEnd;
	ClimbElapsed = Response.ClimbElapsed;
	ClimbSupport = Response.ClimbSupport;
	UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] CorrectionPath Role=Client Elapsed=%.3f Start=%s End=%s Support=%s"),
		ClimbElapsed, *ClimbStart.ToCompactString(), *ClimbEnd.ToCompactString(), *GetPathNameSafe(ClimbSupport.Get()));
}

void UYKCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bSprintRequiresRelease, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bIsSprinting, COND_SkipOwner);
	DOREPLIFETIME(UYKCharacterMovementComponent, MoveSpeedBuffMultiplier);
}
