#include "Components/YKCharacterMovementComponent.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/ScopedMovementUpdate.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace
{
	constexpr float SeamTolerance = 2.0f;

	//벽에 붙는 입력 각도. 누른 방향이 벽 정면에서 이 각도 안이면 벽으로 봄. 이미 붙어 있으면 더 넓게 허용해 벽을 따라 옆으로 미끄러질 수 있게 함
	TAutoConsoleVariable<float> CVarWallEnterMaxAngle(TEXT("yk.Wall.EnterMaxAngle"), 70.0f,
		TEXT("Max angle (deg) between input and wall-facing direction to start sticking to a wall."));
	TAutoConsoleVariable<float> CVarWallStayMaxAngle(TEXT("yk.Wall.StayMaxAngle"), 80.0f,
		TEXT("Max angle (deg) between input and wall-facing direction to stay on a wall."));

	//머리에 든 아이템이나 손에 든 무기가 벽·턱 검사에 걸려 매달리기가 풀리지 않도록 붙어 있는 액터도 무시함
	void IgnoreAttachedActors(FCollisionQueryParams& Params, const ACharacter* Character)
	{
		TArray<AActor*> Attached;
		Character->GetAttachedActors(Attached, true, true);
		Params.AddIgnoredActors(Attached);
	}

	//서버·클라이언트·보정 재실행 중 어느 쪽 판정인지 로그에서 구분함
	const TCHAR* LedgeLogRole(const ACharacter* Character)
	{
		if (!Character)
		{
			return TEXT("None");
		}
		if (Character->GetLocalRole() == ROLE_Authority)
		{
			return TEXT("Server");
		}
		return Character->bClientUpdating ? TEXT("ClientReplay") : TEXT("Client");
	}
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
	IgnoreAttachedActors(Params, CharacterOwner);
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, Start + Direction * 48.0f,
		FQuat::Identity, Capsule->GetCollisionObjectType(), FCollisionShape::MakeSphere(Radius),
		Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
	//처음 붙을 때와 이미 붙어 있을 때 허용 각도를 다르게 둠
	const bool bAlreadyOnWall = bTouchingInputWall || IsLedgeHanging();
	const float MaxAngle = FMath::Clamp(bAlreadyOnWall ? CVarWallStayMaxAngle.GetValueOnGameThread() : CVarWallEnterMaxAngle.GetValueOnGameThread(), 10.0f, 89.0f);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MaxAngle));
	return bHit && !Hit.bStartPenetrating && Hit.GetComponent()
		&& Hit.GetComponent()->GetCollisionObjectType() == ECC_WorldStatic
		&& FMath::Abs(Hit.ImpactNormal.Z) <= 0.2f && FVector::DotProduct(Direction, IsLedgeHanging() ? Hit.Normal : Hit.ImpactNormal) < -MinDot;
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
	IgnoreAttachedActors(Params, CharacterOwner);
	const FVector ProbeStart = Probe + FVector::UpVector * HalfHeight;
	if (!GetWorld()->LineTraceSingleByChannel(Top, ProbeStart, Probe + FVector::UpVector * (HalfHeight * 0.1f),
		Capsule->GetCollisionObjectType(), Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
		|| Top.bStartPenetrating || !IsWalkable(Top))
	{
		return false;
	}
	UPrimitiveComponent* TopComponent = Top.GetComponent();
	if (!IsValid(TopComponent))
	{
		return false;
	}
	if (TopComponent == Wall.GetComponent())
	{
		return true;
	}
	if (TopComponent->GetCollisionObjectType() != ECC_WorldStatic)
	{
		return false;
	}

	//별도 덮개인 경우 벽 자체의 윗끝을 찾고, 그 자리에서 덮개의 충돌 형상이 맞닿는지 확인한다.
	const FVector SeamStart = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, ProbeStart.Z) - Outward * 1.0f;
	const FVector SeamEnd(SeamStart.X, SeamStart.Y, Wall.ImpactPoint.Z - SeamTolerance);
	FHitResult WallRim;
	return Wall.GetComponent()->LineTraceComponent(WallRim, SeamStart, SeamEnd, Params)
		&& !WallRim.bStartPenetrating && WallRim.ImpactNormal.Z > 0.0f
		&& TopComponent->OverlapComponent(WallRim.ImpactPoint, FQuat::Identity, FCollisionShape::MakeSphere(SeamTolerance));
}

bool UYKCharacterMovementComponent::TryClimbLedge(const FHitResult& Wall, const FHitResult& Top)
{
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector Inward = -Wall.ImpactNormal.GetSafeNormal2D();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector ProbeRange = FVector::UpVector * (Radius + MaxStepHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKLedgeLanding), false, CharacterOwner);
	IgnoreAttachedActors(Params, CharacterOwner);
	//안쪽에서 착지점을 찾지 못하면 FindLedgeTop에서 확인한 가장자리를 사용함
	FHitResult Landing = Top;
	for (const float Depth : {1.0f, 0.5f})
	{
		const FVector Probe = Top.ImpactPoint + Inward * (Radius * Depth);
		FHitResult Inside;
		if (!GetWorld()->LineTraceSingleByChannel(Inside, Probe + ProbeRange, Probe - ProbeRange,
			Capsule->GetCollisionObjectType(), Params, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
			|| Inside.bStartPenetrating || !IsWalkable(Inside))
		{
			continue;
		}
		UPrimitiveComponent* Support = Inside.GetComponent();
		if (Support != Top.GetComponent() && Support != Wall.GetComponent())
		{
			//별도 발판은 잡은 턱에 맞닿고 걸어 오를 수 있는 높이일 때만 허용함
			if (!IsValid(Support) || Support->GetCollisionObjectType() != ECC_WorldStatic
				|| FMath::Abs(Inside.ImpactPoint.Z - Top.ImpactPoint.Z) > MaxStepHeight
				|| !Support->OverlapComponent(Top.ImpactPoint, FQuat::Identity, FCollisionShape::MakeSphere(SeamTolerance)))
			{
				continue;
			}
		}
		Landing = Inside;
		break;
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
	FFindFloorResult Floor;
	if (!Hit.bBlockingHit)
	{
		const FVector RaisedStart = UpdatedComponent->GetComponentLocation();
		const FVector ShortLanding = FMath::Lerp(RaisedStart, Destination, 0.6);
		bool bUseShortLanding = false;
		{
			//전체 전진 거리의 60%에서 같은 턱이 캡슐을 받치는지 먼저 확인한다.
			FScopedMovementUpdate ShortProbe(UpdatedComponent, EScopedUpdate::DeferredUpdates);
			MoveUpdatedComponent(ShortLanding - RaisedStart, Facing, true, &Hit);
			if (!Hit.bBlockingHit)
			{
				FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
				UPrimitiveComponent* Support = Floor.HitResult.GetComponent();
				bUseShortLanding = Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() <= MAX_FLOOR_DIST + SeamTolerance
					&& (Support == Landing.GetComponent() || Support == Top.GetComponent());
			}
			if (!bUseShortLanding)
			{
				ShortProbe.RevertMove();
			}
		}
		if (bUseShortLanding)
		{
			Destination = ShortLanding;
		}
		else
		{
			//짧게 딛기 어려운 창틀에서는 기존 착지점까지 검사한다.
			MoveUpdatedComponent(Destination - RaisedStart, Facing, true, &Hit);
			if (!Hit.bBlockingHit)
			{
				FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
			}
		}
	}
	//목표 지점은 잡은 턱의 윗면에서 찾되, 경계에서는 인접한 고정 바닥이 캡슐을 받칠 수 있다.
	UPrimitiveComponent* LandingFloor = Floor.HitResult.GetComponent();
	const bool bSupportedFloor = IsValid(LandingFloor) && (LandingFloor == Top.GetComponent()
		|| LandingFloor->GetCollisionObjectType() == ECC_WorldStatic);
	if (Hit.bBlockingHit || !Floor.IsWalkableFloor() || Floor.GetDistanceToFloor() > MaxStepHeight || !bSupportedFloor)
	{
		if (Hit.bBlockingHit)
		{
			UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] %s Hit=%s"),
				bBlockedAbove ? TEXT("BlockedAbove") : TEXT("BlockedInward"), *GetPathNameSafe(Hit.GetComponent()));
		}
		else
		{
			//착지 거부 조건이 겹칠 수 있어 각 검사 결과를 같은 줄에 기록함
			UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] LandingRejected Walkable=%d FloorHit=%d NormalZ=%.3f Distance=%.2f MaxStep=%.2f TooFar=%d SupportedFloor=%d Edge=%s Floor=%s"),
				Floor.IsWalkableFloor(), Floor.bBlockingHit, Floor.HitResult.ImpactNormal.Z,
				Floor.GetDistanceToFloor(), MaxStepHeight, Floor.GetDistanceToFloor() > MaxStepHeight,
				bSupportedFloor, *GetPathNameSafe(Top.GetComponent()),
				*GetPathNameSafe(Floor.HitResult.GetComponent()));
		}
		Climb.RevertMove();
		return false;
	}
	//위 두 번의 스윕은 사전 검사다. 실제 이동은 시작 지점에서 프레임마다 진행함
	Climb.RevertMove();
	ClimbStart = Start;
	ClimbEnd = Destination;
	ClimbSupport = LandingFloor;
	ClimbElapsed = 0.0f;
	SetMovementMode(MOVE_Custom, LedgeClimbMode);
	UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] ClimbStarted Role=%s Edge=%s Floor=%s Start=%s End=%s"), LedgeLogRole(CharacterOwner),
		*GetPathNameSafe(Top.GetComponent()), *GetPathNameSafe(LandingFloor), *Start.ToCompactString(), *Destination.ToCompactString());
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
	const float PreviousTime = ClimbElapsed / Duration;
	ClimbElapsed = FMath::Min(ClimbElapsed + DeltaTime, Duration);
	const float Time = ClimbElapsed / Duration;
	const float LiftEnd = FMath::Clamp(LedgeClimbLiftEnd, 0.1f, 0.85f);
	const float LiftStart = FMath::Clamp(LedgeClimbLiftStart, 0.0f, LiftEnd - 0.05f);
	const float LiftAlpha = FMath::SmoothStep(LiftStart, LiftEnd, Time);
	const double TargetZ = FMath::Lerp(ClimbStart.Z, ClimbEnd.Z, static_cast<double>(LiftAlpha));

	//팔로 몸을 당긴 뒤 상승 구간의 후반부터 전진을 겹친다.
	const float ForwardStart = FMath::Lerp(LiftStart, LiftEnd, 0.55f);
	const float ForwardAlpha = FMath::SmoothStep(ForwardStart, 1.0f, Time);
	const FVector Before = UpdatedComponent->GetComponentLocation();
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	FHitResult Hit;
	MoveUpdatedComponent(FVector::UpVector * (TargetZ - Before.Z), Rotation, true, &Hit);
	if (!Hit.bBlockingHit && ForwardAlpha > 0.0f)
	{
		//창틀 때문에 늦어진 거리는 남은 시간에 나누어 이동한다.
		const float PreviousAlpha = FMath::SmoothStep(ForwardStart, 1.0f, PreviousTime);
		const float Step = ForwardAlpha >= 1.0f ? 1.0f : (ForwardAlpha - PreviousAlpha) / (1.0f - PreviousAlpha);
		FVector Remaining = ClimbEnd - UpdatedComponent->GetComponentLocation();
		Remaining.Z = 0.0;

		FScopedMovementUpdate ForwardMove(UpdatedComponent, EScopedUpdate::DeferredUpdates);
		MoveUpdatedComponent(Remaining * Step, Rotation, true, &Hit);
		if (Time < LiftEnd && !Hit.bStartPenetrating)
		{
			//창틀에 닿으면 이번 프레임에 갈 수 있는 거리만 전진한다.
			//그 위치에서 남은 상승이 막히면 전진만 취소하고 바깥쪽에서 계속 올라간다.
			const double LiftRemaining = ClimbEnd.Z - UpdatedComponent->GetComponentLocation().Z;
			FHitResult ClearanceHit;
			{
				FScopedMovementUpdate ClearanceProbe(UpdatedComponent, EScopedUpdate::DeferredUpdates);
				MoveUpdatedComponent(FVector::UpVector * LiftRemaining, Rotation, true, &ClearanceHit);
				ClearanceProbe.RevertMove();
			}
			if (ClearanceHit.bBlockingHit)
			{
				ForwardMove.RevertMove();
			}
			Hit = FHitResult();
		}
	}
	if (Hit.bBlockingHit)
	{
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Falling);
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] Interrupted Role=%s Hit=%s Loc=%s Elapsed=%.3f Start=%s End=%s"), LedgeLogRole(CharacterOwner),
			*GetPathNameSafe(Hit.GetComponent()), *UpdatedComponent->GetComponentLocation().ToCompactString(), ClimbElapsed,
			*ClimbStart.ToCompactString(), *ClimbEnd.ToCompactString());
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
		UE_LOG(LogTemp, Log, TEXT("[LedgeClimb] %s Role=%s"), bLanded ? TEXT("Climbed") : TEXT("LostFloor"), LedgeLogRole(CharacterOwner));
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
	IgnoreAttachedActors(Params, CharacterOwner);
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
	if (Hit.bStartPenetrating || !FindInputWall(Facing, Wall) || Wall.Distance > WallContactDistance || !FindLedgeTop(Wall, NewTop))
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
	if (Hit.bStartPenetrating || !FindInputWall(NextFacing, Wall) || Wall.Distance > WallContactDistance || !FindLedgeTop(Wall, NewTop))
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
		else if (FMath::Abs(Side) > 0.1f && LedgeShimmySpeed > 0.0f && !TryStartCornerTurn(Side))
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
	//전신 공격 중에는 공격을 시작한 방향을 유지함. 이동 방향으로 몸을 돌리면 어디를 때리는지 알기 어려움
	if (const AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(CharacterOwner))
	{
		if (PlayerCharacter->IsAttackMoveLocked())
		{
			return;
		}
	}
	//매달린 동안 몸은 잡은 벽을 바라보고 카메라는 자유롭게 회전함
	if (IsLedgeHanging() || IsLedgeClimbing())
	{
		return;
	}
	//벽에 붙어 미끄러지는 동안 몸은 벽을 바라봄. 이동 방향으로 돌면 벽 애니메이션 손이 허공을 짚음
	if (IsWallSliding() && !WallRight.IsNearlyZero())
	{
		//WallRight는 벽 법선과 위쪽의 외적이라, 다시 위쪽과 외적하면 벽 쪽 방향이 나옴
		const FRotator Current = UpdatedComponent->GetComponentRotation();
		const FRotator FaceWall(0.0f, FVector::CrossProduct(WallRight, FVector::UpVector).Rotation().Yaw, 0.0f);
		//평소 몸 돌리는 속도(RotationRate)를 그대로 써서 갑자기 휙 돌지 않게 함. 음수면 즉시 돌림
		const FRotator Next = RotationRate.Yaw < 0.0f ? FaceWall : FMath::RInterpConstantTo(Current, FaceWall, DeltaTime, RotationRate.Yaw);
		MoveUpdatedComponent(FVector::ZeroVector, Next, false);
		return;
	}
	Super::PhysicsRotation(DeltaTime);
}
