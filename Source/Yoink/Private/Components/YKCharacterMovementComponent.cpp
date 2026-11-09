#include "Components/YKCharacterMovementComponent.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/YKStaminaComponent.h"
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
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return FSavedMove_Character::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
	{
		//누르기/떼기 경계의 이동을 합치면 입력 전환 시점이 사라지므로 분리함
		const FYKSavedMove* OtherMove = static_cast<const FYKSavedMove*>(NewMove.Get());
		return bSavedWantsToSprint == OtherMove->bSavedWantsToSprint
			&& FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAcceleration, FNetworkPredictionData_Client_Character& ClientData) override
	{
		FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAcceleration, ClientData);
		const UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		bSavedWantsToSprint = Movement->IsSprintRequested();
	}

	virtual void PrepMoveFor(ACharacter* Character) override
	{
		FSavedMove_Character::PrepMoveFor(Character);
		UYKCharacterMovementComponent* Movement = CastChecked<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		Movement->SetSprintRequested(bSavedWantsToSprint);
	}

private:
	bool bSavedWantsToSprint = false;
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

void UYKCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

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
	const bool bCurrentRequiresRelease = bSprintRequiresRelease;
	const bool bReplayedMoves = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bCurrentSprintRequest;
	bSprintRequiresRelease = bCurrentRequiresRelease;
	return bReplayedMoves;
}

void UYKCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bSprintRequiresRelease, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKCharacterMovementComponent, bIsSprinting, COND_SkipOwner);
}
