#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "YKCharacterMovementComponent.generated.h"

class UYKCarryComponent;
class UYKStaminaComponent;
struct FYKCharacterStatsRow;

//서버 보정에 등반 경로를 함께 실어, 서버만 등반을 시작한 경우에도 클라이언트가 같은 경로를 이어가게 함
struct FYKMoveResponseData : public FCharacterMoveResponseDataContainer
{
	virtual void ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap) override;

	bool bHasClimbPath = false;
	FVector ClimbStart = FVector::ZeroVector;
	FVector ClimbEnd = FVector::ZeroVector;
	float ClimbElapsed = 0.0f;
	TWeakObjectPtr<UPrimitiveComponent> ClimbSupport;
};

//기본 이동 기능을 유지하면서 달리기 입력과 속도 판정을 확장함
UCLASS()
class YOINK_API UYKCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UYKCharacterMovementComponent();

	//DT_CharacterStats 행 값을 적용함. 캐릭터가 PostInitializeComponents에서 부름
	void ApplyCharacterStats(const FYKCharacterStatsRow& Stats);

	void SetSprintRequested(bool bRequested);
	bool IsSprintRequested() const;
	void RequestWallJump();

	//다음 이동에서 대시를 시도함. 조건(스태미나, 이동 모드)은 이동 처리에서 서버·클라이언트가 같게 판정함
	void RequestDash();
	bool IsDashing() const { return DashTimeRemaining > 0.0f; }
	FVector GetDashDirection() const { return DashDirection; }
	//서버 전용. 박치기로 부딪혔을 때 대시를 끝냄
	void StopDash();
	void UpdateLedgeInput(const FVector2D& Axes, const FVector& CameraForward, const FVector& CameraRight);

	UFUNCTION(BlueprintPure, Category = "Wall Movement")
	bool IsLedgeHanging() const;

	UFUNCTION(BlueprintPure, Category = "Wall Movement")
	bool IsLedgeClimbing() const;

	//벽을 향해 입력하며 붙어서 내려가는 중. 입력으로 계산해서 내 화면과 서버에서만 정확함. 다른 화면은 캐릭터의 복제 값을 씀
	UFUNCTION(BlueprintPure, Category = "Wall Movement")
	//벽에 붙어 있으면 벽을 정면으로 볼 때의 오른쪽 축과 벽 쪽 축을 돌려준다.
	bool GetWallAxes(FVector& OutWallIn, FVector& OutWallRight) const;
	//대시 한 번에 드는 스태미나
	float GetDashStaminaCost() const;
	bool IsWallSliding() const { return IsFalling() && bTouchingInputWall && Velocity.Z <= 0.0; }

	int8 GetWallSlidePosePercent() const { return WallSlidePosePercent; }

	UFUNCTION(BlueprintPure, Category = "Sprint")
	bool IsSprinting() const;

	float GetSprintSpeedMultiplier() const { return SprintSpeedMultiplier; }

	//고갈된 뒤에도 달리기 키를 계속 누르고 있는지 알려줌
	bool IsHoldingSprintAfterExhaustion() const { return bSprintRequiresRelease && bWantsToSprint; }

	// 서버에서 이동 속도 버프를 적용함
	void ApplyMoveSpeedBuff(float Multiplier, float Duration);
private:
	friend class FYKSavedMove;
	friend struct FYKMoveResponseData;
	struct FLedgeMove;
	void UpdateWallAndLedgeMovement();
	void UpdateWallContact(FLedgeMove& Move);
	void UpdateHanging(FLedgeMove& Move);
	void TryWallJumpOrGrab(FLedgeMove& Move);
	void LogLedgeGrab(const FLedgeMove& Move);
	void LogLedgeRelease(const FLedgeMove& Move, const TCHAR* ReleaseReason) const;
	void UpdateSprintState();
	void UpdateDash(float DeltaSeconds);
	bool TryStartDash();

	// 이동 속도 버프가 종료되면 배율을 원래대로 복구함
	void EndMoveSpeedBuff();

	static constexpr uint8 LedgeHangMode = 1;
	static constexpr uint8 LedgeClimbMode = 2;
	static constexpr uint8 LedgeCornerMode = 3;


	bool FindInputWall(const FVector& Direction, FHitResult& Hit) const;
	bool FindLedgeTop(const FHitResult& Wall, FHitResult& Top) const;
	bool TryClimbLedge(const FHitResult& Wall, const FHitResult& Top);
	void AdvanceLedgeClimb(float DeltaTime);
	bool MoveAlongLedge(float Distance);
	bool TryStartCornerTurn(float Side);
	void AdvanceCornerTurn(float DeltaTime);
	float CornerElapsed = 0.0f;
	float CornerTravel = 0.0f;

	//초반에는 잠시 손을 고정하고, 옆면에 가까워지면 다시 감속함
	UPROPERTY(EditDefaultsOnly, Category = "Wall Movement", meta = (ClampMin = "0.1", Units = "s"))
	float LedgeCornerDuration = 0.45f;
	FVector ClimbStart = FVector::ZeroVector;
	FVector ClimbEnd = FVector::ZeroVector;
	float ClimbElapsed = 0.0f;
	TWeakObjectPtr<UPrimitiveComponent> ClimbSupport;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "0.10", Units = "s"))
	float LedgeClimbDuration = 1.1f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (Units = "cm"))
	float LedgeHangTopOffset = 50.0f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement")
	float LedgeClimbLiftStart = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement")
	float LedgeClimbLiftEnd = 0.8f;

	//매달린 채 턱을 따라 이동하는 속도(cm/s)
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float LedgeShimmySpeed = 80.0f;

	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void PhysicsRotation(float DeltaTime) override;
	virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;
	virtual FVector GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration) override;

	//벽을 향해 입력하는 동안의 최대 하강 속도(cm/s)
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "1"))
	float WallSlideSpeed = 140.0f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "1"))
	float WallJumpOutSpeed = 180.0f;

	//일반 점프 속도에 곱하는 수직 배율
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "0.01"))
	float WallJumpUpSpeedMultiplier = 0.9f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "0.1", ClampMax = "1"))
	float WallJumpCarryMinHeightRatio;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Wall Movement", meta = (ClampMin = "1"))
	float WallJumpCarryFullWeight;

	//0이면 정점·하강 중에만, 양수이면 그 속도 이하의 상승 중에도 턱을 잡는다.
	UPROPERTY(EditDefaultsOnly, Category = "Wall Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxGrabRiseSpeed = 100.0f;

	//턱 진입과 옆이동에서 같은 벽 접촉 거리를 사용함
	UPROPERTY(EditDefaultsOnly, Category = "Wall Movement", meta = (ClampMin = "0", Units = "cm"))
	float WallContactDistance = 7.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Wall Movement", meta = (ClampMin = "0", ClampMax = "1"))
	float MinAirControlNearWall = 0.65f;

	UPROPERTY(EditDefaultsOnly, Category = "Wall Movement", meta = (ClampMin = "0", ClampMax = "1"))
	double LedgeReleaseMinDot = 0.4;

	FVector2D HeldInputSigns = FVector2D::ZeroVector;
	FVector2D ReleaseInputAxis = FVector2D::ZeroVector;
	bool bWantsLedgeRelease = false;
	bool bWallJumpRequested = false;
	bool bNearInputWall = false;
	bool bTouchingInputWall = false;
	FVector WallRight = FVector::ZeroVector;
	int8 WallSlideSide = 0;
	int8 WallSlidePosePercent = 0;

	//로컬 진단용으로 직전 턱 잡기 결과만 보관함
	FName LastLedgeGrabReason = NAME_None;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;
	//이동이 꺼지면(기절·빙결 등) 진행 중인 대시와 대기 중인 대시 요청을 지움
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual float GetMaxSpeed() const override;
	//밟고 있는 아이템이 움직이거나 돌아도 위치·회전·시점을 따라가지 않음
	virtual void UpdateBasedMovement(float DeltaSeconds) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual void ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	FYKMoveResponseData YKMoveResponseData;

	UPROPERTY(Transient)
	TObjectPtr<UYKStaminaComponent> StaminaComponent;

	UPROPERTY(Transient)
	TObjectPtr<UYKCarryComponent> CarryComponent;

	//기존 MaxWalkSpeed에 곱하며 단위는 배율임
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Sprint", meta = (ClampMin = "0.0"))
	float SprintStaminaCostPerSecond = 100.0f / 4.2f;

	//물건을 들고 달릴 때 무게 1당 늘어나는 스태미나 소모 비율
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Sprint", meta = (ClampMin = "0.0"))
	float CarrySprintStaminaPerWeight = 0.02f;

	//이동 입력과 함께 서버에 전달할 의도이며 허용 결과와 구분함
	bool bWantsToSprint = false;

	//대시 요청은 한 번만 쓰고 지움. 남은 시간과 방향은 이동 기록에 같이 저장해 재실행 때 같은 대시를 이어감
	bool bWantsToDash = false;
	float DashTimeRemaining = 0.0f;
	FVector DashDirection = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashSpeed = 1200.0f;
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashDuration = 0.25f;
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashStaminaCostRatio = 0.6f;
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashRecoveryMultiplier = 0.25f;
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashRecoverySeconds = 3.0f;
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Dash")
	float DashCarryDistanceScale = 0.5f;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Sprint")
	bool bIsSprinting = false;

	//고갈 후 키를 계속 누르고 있어도 자동으로 달리기를 재시작하지 않음
	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Sprint")
	bool bSprintRequiresRelease = false;

	// 현재 적용 중인 이동 속도 버프 배율
	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Move Speed Buff")
	float MoveSpeedBuffMultiplier = 1.0f;

	// 버프 지속시간을 관리하는 타이머
	FTimerHandle MoveSpeedBuffTimerHandle;
};
