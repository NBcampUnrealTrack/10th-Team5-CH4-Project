#include "Components/YKCharacterMovementComponent.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Components/YKStaminaComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "Engine/ScopedMovementUpdate.h"

namespace
{
	constexpr uint8 LedgeHangMode = 1;
	constexpr uint8 LedgeClimbMode = 2;
	constexpr uint8 LedgeCornerMode = 3;
}

//달리기 입력을 이동 기록에 보존해 서버 전달과 보정 후 재실행에 사용함
class FYKSavedMove : public FSavedMove_Character
{
public:
	virtual void Clear() override
	{
		FSavedMove_Character::Clear();
		bSavedWantsToSprint = false;
		bSavedWallJump = false;
		bSavedClimbing = false;
		bSavedTurning = false;
		SavedSupport.Reset();
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return FSavedMove_Character::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0)
			| (bSavedWallJump ? FLAG_Custom_1 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
	{
		//누르기/떼기 경계의 이동을 합치면 입력 전환 시점이 사라지므로 분리함
		const FYKSavedMove* OtherMove = static_cast<const FYKSavedMove*>(NewMove.Get());
		return !bSavedTurning && !OtherMove->bSavedTurning && !bSavedClimbing && !OtherMove->bSavedClimbing && !bSavedWallJump && !OtherMove->bSavedWallJump && bSavedWantsToSprint == OtherMove->bSavedWantsToSprint
			&& FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAcceleration, FNetworkPredictionData_Client_Character& ClientData) override
	{
		FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAcceleration, ClientData);
		const UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		bSavedWantsToSprint = Movement->IsSprintRequested();
		bSavedWallJump = Movement->bWallJumpRequested;
		bSavedClimbing = Movement->IsLedgeClimbing();
		bSavedTurning = Movement->MovementMode == MOVE_Custom && Movement->CustomMovementMode == LedgeCornerMode;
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
		//서버 보정 뒤에도 해당 이동이 시작된 시점의 등반 경로와 진행 시간을 사용함
		if (bSavedTurning && Movement->MovementMode == MOVE_Custom && Movement->CustomMovementMode == LedgeCornerMode)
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
	JumpZVelocity = 594.0f;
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

void UYKCharacterMovementComponent::RequestWallJump()
{
	bWallJumpRequested = IsFalling() || IsLedgeHanging();
}

bool UYKCharacterMovementComponent::IsLedgeHanging() const
{
	return MovementMode == MOVE_Custom && (CustomMovementMode == LedgeHangMode || CustomMovementMode == LedgeCornerMode);
}

bool UYKCharacterMovementComponent::IsLedgeClimbing() const
{
	return MovementMode == MOVE_Custom && CustomMovementMode == LedgeClimbMode;
}

bool UYKCharacterMovementComponent::FindInputWall(const FVector& Direction, FHitResult& Hit) const
{
	if ((!IsFalling() && !IsLedgeHanging()) || Direction.IsNearlyZero() || !CharacterOwner)
	{
		return false;
	}

	//캡슐 허리 높이에서 입력 방향으로 검사해 바닥, 천장, 운반 아이템을 제외함
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Start = Capsule->GetComponentLocation();
	const float Radius = FMath::Max(1.0f, Capsule->GetScaledCapsuleRadius() - 2.0f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKWallMovement), false, CharacterOwner);
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, Start + Direction * 48.0f,
		FQuat::Identity, Capsule->GetCollisionObjectType(), FCollisionShape::MakeSphere(Radius),
		Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
	return bHit && !Hit.bStartPenetrating && Hit.GetComponent()
		&& Hit.GetComponent()->GetCollisionObjectType() == ECC_WorldStatic
		&& FMath::Abs(Hit.ImpactNormal.Z) <= 0.2f && FVector::DotProduct(Direction, IsLedgeHanging() ? Hit.Normal : Hit.ImpactNormal) < -0.5f;
}

bool UYKCharacterMovementComponent::FindLedgeTop(const FHitResult& Wall, FHitResult& Top) const
{
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	//벽 안쪽 가장자리에서 아래로 검사해 허리와 머리 사이에 잡을 수 있는 윗면이 있는지 확인함
	//바깥 코너에서는 구 중심에서 접점 쪽으로 들어가야 윗면 안쪽을 검사할 수 있음
	const FVector Outward = IsLedgeHanging() ? Wall.Normal.GetSafeNormal2D() : Wall.ImpactNormal.GetSafeNormal2D();
	FVector Probe = Wall.ImpactPoint - Outward * 8.0f;
	Probe.Z = Center.Z;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKLedgeTop), false, CharacterOwner);
	return GetWorld()->LineTraceSingleByChannel(Top, Probe + FVector::UpVector * HalfHeight,
		Probe + FVector::UpVector * (HalfHeight * 0.1f), Capsule->GetCollisionObjectType(), Params,
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
		&& !Top.bStartPenetrating && Top.GetComponent() == Wall.GetComponent() && IsWalkable(Top);
}

bool UYKCharacterMovementComponent::TryClimbLedge(const FHitResult& Wall, const FHitResult& Top)
{
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector Inward = -Wall.ImpactNormal.GetSafeNormal2D();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector ProbeRange = FVector::UpVector * (Radius + MaxStepHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKLedgeLanding), false, CharacterOwner);
	FHitResult Landing;
	//가장자리에서 잰 높이를 그대로 쓰면 경사면에서 둥근 캡슐 바닥이 파고들 수 있음
	//깊은 지점이 턱 너머의 빈 공간이면, 같은 윗면에서 더 가까운 착지 위치를 찾음
	bool bHasSupport = false;
	for (const float Depth : {1.0f, 0.5f, 0.0f})
	{
		const FVector Probe = Top.ImpactPoint + Inward * (Radius * Depth);
		if (GetWorld()->LineTraceSingleByChannel(Landing, Probe + ProbeRange, Probe - ProbeRange,
			Capsule->GetCollisionObjectType(), Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
			&& IsWalkable(Landing) && Landing.GetComponent() == Top.GetComponent())
		{
			bHasSupport = true;
			break;
		}
	}
	if (!bHasSupport)
	{
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] NoLandingSupport Edge=%s Inside=%s"), *GetNameSafe(Top.GetComponent()), *GetNameSafe(Landing.GetComponent()));
		return false;
	}
	//평면 법선에 구의 반지름만큼 여유를 두고, 진입 경로의 양 끝 중 높은 쪽을 먼저 넘음
	const float NormalZ = FMath::Max(0.01f, FMath::Min(Top.ImpactNormal.Z, Landing.ImpactNormal.Z));
	FVector Destination = Landing.ImpactPoint;
	Destination.Z = FMath::Max(Top.ImpactPoint.Z, Landing.ImpactPoint.Z) + Capsule->GetScaledCapsuleHalfHeight()
		+ Radius * (1.0f / NormalZ - 1.0f) + MAX_FLOOR_DIST;

	//위로 몸을 빼고 안쪽으로 이동한다. 천장·난간에 막히거나 발판이 좁으면 처음 위치로 되돌림
	FScopedMovementUpdate Climb(UpdatedComponent, EScopedUpdate::DeferredUpdates);
	FHitResult Hit;
	const FQuat Facing = UpdatedComponent->GetComponentQuat();
	MoveUpdatedComponent(FVector::UpVector * (Destination.Z - Start.Z), Facing, true, &Hit);
	const bool bBlockedAbove = Hit.bBlockingHit;
	if (!Hit.bBlockingHit)
	{
		MoveUpdatedComponent(Destination - UpdatedComponent->GetComponentLocation(), Facing, true, &Hit);
	}
	FFindFloorResult Floor;
	if (!Hit.bBlockingHit)
	{
		FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
	}
	if (!Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() > MaxStepHeight
		|| Floor.HitResult.GetComponent() != Top.GetComponent())
	{
		if (Hit.bBlockingHit)
		{
			UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] %s Hit=%s"),
				bBlockedAbove ? TEXT("BlockedAbove") : TEXT("BlockedInward"), *GetPathNameSafe(Hit.GetComponent()));
		}
		else
		{
			//착지 거부 조건이 겹칠 수 있어 각 검사 결과를 같은 줄에 기록함
			UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] LandingRejected Walkable=%d FloorHit=%d NormalZ=%.3f Distance=%.2f MaxStep=%.2f TooFar=%d SameComponent=%d Edge=%s Floor=%s"),
				Floor.IsWalkableFloor(), Floor.bBlockingHit, Floor.HitResult.ImpactNormal.Z,
				Floor.GetDistanceToFloor(), MaxStepHeight, Floor.GetDistanceToFloor() > MaxStepHeight,
				Floor.HitResult.GetComponent() == Top.GetComponent(), *GetPathNameSafe(Top.GetComponent()),
				*GetPathNameSafe(Floor.HitResult.GetComponent()));
		}
		Climb.RevertMove();
		return false;
	}
	//위 두 번의 스윕은 사전 검사다. 실제 이동은 시작 지점에서 프레임마다 진행함
	Climb.RevertMove();
	ClimbStart = Start;
	ClimbEnd = Destination;
	ClimbSupport = Landing.GetComponent();
	ClimbElapsed = 0.0f;
	SetMovementMode(MOVE_Custom, LedgeClimbMode);
	UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] ClimbStarted"));
	return true;
}

void UYKCharacterMovementComponent::AdvanceLedgeClimb(float DeltaTime)
{
	//관찰자 캐릭터는 서버에서 받은 위치와 네트워크 스무딩을 따름
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}
	if (!ClimbSupport.IsValid())
	{
		SetMovementMode(MOVE_Falling);
		return;
	}
	const float Duration = FMath::Max(0.1f, LedgeClimbDuration);
	ClimbElapsed = FMath::Min(ClimbElapsed + DeltaTime, Duration);
	const float Time = ClimbElapsed / Duration;
	const FVector Corner(ClimbStart.X, ClimbStart.Y, ClimbEnd.Z);
	const FVector Lift = FMath::Lerp(ClimbStart, Corner, FMath::SmoothStep(0.0f, 0.60f, Time));
	const FVector Forward = (ClimbEnd - Corner) * FMath::SmoothStep(0.60f, 1.0f, Time);
	const FVector Before = UpdatedComponent->GetComponentLocation();
	FHitResult Hit;
	//한 프레임이 두 구간에 걸쳐도 수직 이동을 먼저 끝내 모서리를 대각선으로 관통하지 않음
	MoveUpdatedComponent(FVector::UpVector * (Lift.Z - Before.Z), UpdatedComponent->GetComponentQuat(), true, &Hit);
	if (!Hit.bBlockingHit)
	{
		MoveUpdatedComponent(Lift + Forward - UpdatedComponent->GetComponentLocation(), UpdatedComponent->GetComponentQuat(), true, &Hit);
	}
	if (Hit.bBlockingHit)
	{
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Falling);
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] Interrupted Hit=%s"), *GetNameSafe(Hit.GetComponent()));
		return;
	}
	Velocity = (UpdatedComponent->GetComponentLocation() - Before) / FMath::Max(DeltaTime, UE_SMALL_NUMBER);
	if (ClimbElapsed >= Duration)
	{
		FFindFloorResult Floor;
		FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
		const bool bLanded = Floor.IsWalkableFloor() && Floor.HitResult.GetComponent() == ClimbSupport.Get()
			&& Floor.GetDistanceToFloor() <= MaxStepHeight;
		Velocity = FVector::ZeroVector;
		SetMovementMode(bLanded ? MOVE_Walking : MOVE_Falling);
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] %s"), bLanded ? TEXT("Climbed") : TEXT("LostFloor"));
	}
}

bool UYKCharacterMovementComponent::TryStartCornerTurn(float Side)
{
	const FVector Facing = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const FVector Along = UpdatedComponent->GetRightVector().GetSafeNormal2D() * FMath::Sign(Side);
	FHitResult Wall, Adjacent;
	if (!FindInputWall(Facing, Wall))
	{
		return false;
	}

	//현재 면의 끝에서만 옆면을 짧게 역추적한다. 평평한 벽에서는 턴을 시작하지 않는다.
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Probe = Wall.ImpactPoint + Facing * 8.0f + Along * 8.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKLedgeCorner), false, CharacterOwner);
	if (!GetWorld()->LineTraceSingleByChannel(Adjacent, Probe, Probe - Along * 16.0f,
		Capsule->GetCollisionObjectType(), Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
		|| Adjacent.bStartPenetrating || !Adjacent.GetComponent() || Adjacent.GetComponent()->GetCollisionObjectType() != ECC_WorldStatic
		|| FVector::DotProduct(Adjacent.ImpactNormal, Along) < 0.95f)
	{
		return false;
	}

	//직각 모서리까지 남은 거리와 캡슐 중심이 돌아가는 사분원 길이, 옆면 안착 여유를 합산한다.
	const float Radius = FVector::Dist2D(UpdatedComponent->GetComponentLocation(), Wall.ImpactPoint);
	const float ToEdge = FVector::DotProduct(Adjacent.ImpactPoint - Wall.ImpactPoint, Along);
	CornerTravel = FMath::Sign(Side) * (FMath::Max(0.0f, ToEdge) + HALF_PI * Radius + 8.0f);
	CornerElapsed = 0.0f;
	SetMovementMode(MOVE_Custom, LedgeCornerMode);
	return true;
}

bool UYKCharacterMovementComponent::MoveAlongLedge(float Distance)
{
	const FVector Facing = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	FHitResult Wall, OldTop, NewTop, Hit;
	if (!FindInputWall(Facing, Wall) || !FindLedgeTop(Wall, OldTop))
	{
		return false;
	}

	//이동한 자리에서도 손을 걸 수 있어야 한다. 턱이 끊기면 직전 위치에 머문다.
	const float PreviousGap = Wall.Distance;
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	FScopedMovementUpdate Shimmy(UpdatedComponent, EScopedUpdate::DeferredUpdates);
	MoveUpdatedComponent(UpdatedComponent->GetRightVector().GetSafeNormal2D() * Distance, Rotation, true, &Hit);
	if (Hit.bStartPenetrating || !FindInputWall(Facing, Wall) || Wall.Distance > 7.0f || !FindLedgeTop(Wall, NewTop))
	{
		Shimmy.RevertMove();
		return false;
	}

	//구 스윕의 접촉 방향은 바깥 코너를 돌 때 두 벽 사이에서 연속적으로 바뀐다.
	//새 접선으로 다음 옆걸음을 이어가고, 직선으로 내디딘 만큼 벌어진 틈만 되돌린다.
	const FVector NextFacing = -Wall.Normal.GetSafeNormal2D();
	const FQuat NextRotation = NextFacing.Rotation().Quaternion();
	const float GapCorrection = FMath::Max(0.0f, Wall.Distance - PreviousGap);
	MoveUpdatedComponent(NextFacing * GapCorrection, NextRotation, true, &Hit);
	if (Hit.bStartPenetrating || !FindInputWall(NextFacing, Wall) || Wall.Distance > 7.0f || !FindLedgeTop(Wall, NewTop))
	{
		Shimmy.RevertMove();
		return false;
	}

	//경사진 윗면에서는 손과 턱의 높이 차이를 유지한다.
	const float HeightChange = NewTop.ImpactPoint.Z - OldTop.ImpactPoint.Z;
	if (!FMath::IsNearlyZero(HeightChange))
	{
		MoveUpdatedComponent(FVector::UpVector * HeightChange, NextRotation, true, &Hit);
		if (Hit.bBlockingHit)
		{
			Shimmy.RevertMove();
			return false;
		}
	}
	return true;
}

void UYKCharacterMovementComponent::AdvanceCornerTurn(float DeltaTime)
{
	const float Duration = FMath::Max(0.1f, LedgeCornerDuration);
	const float Before = FMath::SmoothStep(0.18f, 1.0f, CornerElapsed / Duration);
	CornerElapsed = FMath::Min(CornerElapsed + DeltaTime, Duration);
	const float After = FMath::SmoothStep(0.18f, 1.0f, CornerElapsed / Duration);
	const float Distance = CornerTravel * (After - Before);

	//낮은 프레임률에서도 매 구간의 벽과 윗면을 검사해 빈 공간을 건너뛰지 않는다.
	const int32 Steps = FMath::CeilToInt(FMath::Abs(Distance) / 2.0f);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		if (!MoveAlongLedge(Distance / Steps))
		{
			SetMovementMode(MOVE_Custom, LedgeHangMode);
			return;
		}
	}
	if (CornerElapsed >= Duration)
	{
		SetMovementMode(MOVE_Custom, LedgeHangMode);
	}
}

void UYKCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (IsLedgeClimbing())
	{
		AdvanceLedgeClimb(DeltaTime);
		return;
	}
	if (IsLedgeHanging())
	{
		if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy || DeltaTime < MIN_TICK_TIME)
		{
			return;
		}
		const FVector Start = UpdatedComponent->GetComponentLocation();
		const float Side = FVector::DotProduct(Acceleration.GetSafeNormal2D(), UpdatedComponent->GetRightVector());
		if (CustomMovementMode == LedgeCornerMode)
		{
			AdvanceCornerTurn(DeltaTime);
		}
		else if (!FMath::IsNearlyZero(Side) && LedgeShimmySpeed > 0.0f && !TryStartCornerTurn(Side))
		{
			MoveAlongLedge(Side * LedgeShimmySpeed * DeltaTime);
		}
		Velocity = (UpdatedComponent->GetComponentLocation() - Start) / DeltaTime;
		return;
	}
	Super::PhysCustom(DeltaTime, Iterations);
}

void UYKCharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
	//매달린 동안 몸은 잡은 벽을 바라보고 카메라는 자유롭게 회전함
	if (!IsLedgeHanging() && !IsLedgeClimbing())
	{
		Super::PhysicsRotation(DeltaTime);
	}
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
		if (!bTouchingInputWall || FVector::DotProduct(Input, ProbeDirection) < -0.4f || !FindLedgeTop(WallHit, Top))
		{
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
		const float WallJumpUpSpeed = JumpZVelocity * WallJumpUpSpeedMultiplier;
		Velocity = WallHit.ImpactNormal.GetSafeNormal2D() * WallJumpOutSpeed + FVector::UpVector * WallJumpUpSpeed;
	}
	else if (bTouchingInputWall && Velocity.Z <= 0.0f && FindLedgeTop(WallHit, Top))
	{
		MoveUpdatedComponent(FVector::ZeroVector, (-WallHit.ImpactNormal.GetSafeNormal2D()).Rotation(), false);
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Custom, LedgeHangMode);
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] Hang Edge=%s"), *GetNameSafe(Top.GetComponent()));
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
	return Player && Player->GetCarriedItem() ? GroundSpeed * CarrySpeedMultiplier : GroundSpeed;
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
	const bool bCurrentRequiresRelease = bSprintRequiresRelease;
	const bool bReplayedMoves = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bCurrentSprintRequest;
	bWallJumpRequested = bPendingWallJump;
	bSprintRequiresRelease = bCurrentRequiresRelease;
	return bReplayedMoves;
}

void UYKCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bSprintRequiresRelease, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bIsSprinting, COND_SkipOwner);
}
