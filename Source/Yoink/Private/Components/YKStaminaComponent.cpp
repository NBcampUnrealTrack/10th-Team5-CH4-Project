#include "Components/YKStaminaComponent.h"

#include "Core/YKDataTables.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

void UYKStaminaComponent::ApplyCharacterStats(const FYKCharacterStatsRow& Stats)
{
	MaxStamina = Stats.MaxStamina;
	StaminaRecoveryRate = Stats.StaminaRecoveryRate;
	ExhaustedRecoveryMultiplier = Stats.ExhaustedRecoveryMultiplier;
}

UYKStaminaComponent::UYKStaminaComponent()
{
	//소비 후 회복이 필요한 서버에서만 Tick을 켬
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

float UYKStaminaComponent::GetCurrentStamina() const
{
	return CurrentStamina;
}

float UYKStaminaComponent::GetMaxStamina() const
{
	return MaxStamina;
}

bool UYKStaminaComponent::CanConsumeStamina(float Amount) const
{
	return HasBegunPlay() && FMath::IsFinite(Amount) && Amount >= 0.0f && CurrentStamina >= Amount;
}

bool UYKStaminaComponent::TryConsumeStamina(float Amount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !CanConsumeStamina(Amount))
	{
		return false;
	}

	//무료 행동이나 실패한 소비 요청은 회복 상태를 바꾸지 않음
	if (Amount == 0.0f)
	{
		return true;
	}

	CurrentStamina = FMath::Max(0.0f, CurrentStamina - Amount);
	bRecoveringFromExhaustion = CurrentStamina == 0.0f;
	if (bRecoveringFromExhaustion)
	{
		//고갈되면 소모를 끝냄. 회복 차단이 해제되어야 빠르게 회복함
		bIsConsumingStamina = false;
	}
	UpdateRecoveryTick();
	return true;
}

bool UYKStaminaComponent::RestoreStamina(float Amount)
{

	if (!GetOwner() ||
		!GetOwner()->HasAuthority() ||
		!HasBegunPlay() ||
		!FMath::IsFinite(Amount) ||
		Amount <= 0.0f)
	{
		return false;
	}

	// 최대 스테미나를 초과하지 않도록 회복
	const float PreviousStamina = CurrentStamina;
	CurrentStamina = FMath::Min(MaxStamina, CurrentStamina + Amount);

	// 실제 회복된 양이 없다면 실패
	if (CurrentStamina <= PreviousStamina)
	{
		return false;
	}

	// 아이템으로 회복했다면 고갈 상태에서 벗어난 것으로 처리
	bRecoveringFromExhaustion = false;

	// 회복 Tick 상태 갱신
	UpdateRecoveryTick();

	UE_LOG(LogTemp, Log,
		TEXT("[Stamina] Restored: %.1f -> %.1f"),
		PreviousStamina,
		CurrentStamina);

	return true;
}

void UYKStaminaComponent::SetStaminaConsumptionActive(bool bActive)
{
	if (!HasBegunPlay() || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	//잔량이 없는 상태에서는 지속 소모를 시작할 수 없음
	bIsConsumingStamina = bActive && CurrentStamina > 0.0f;
	UpdateRecoveryTick();
}

void UYKStaminaComponent::SetStaminaRecoveryBlocked(bool bBlocked)
{
	if (!HasBegunPlay() || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	bIsRecoveryBlocked = bBlocked;
	UpdateRecoveryTick();
}

void UYKStaminaComponent::ApplyTimedRecoveryMultiplier(float Multiplier, float DurationSeconds)
{
	if (!HasBegunPlay() || !GetOwner() || !GetOwner()->HasAuthority() || !GetWorld()
		|| !FMath::IsFinite(Multiplier) || !FMath::IsFinite(DurationSeconds) || DurationSeconds <= 0.0f)
	{
		return;
	}

	TimedRecoveryMultiplier = FMath::Max(0.0f, Multiplier);
	TimedRecoveryEndTime = GetWorld()->GetTimeSeconds() + DurationSeconds;
	RefreshRecoveryMultiplier();
}

void UYKStaminaComponent::SetStateRecoveryMultiplier(FName State, float Multiplier)
{
	if (!HasBegunPlay() || !GetOwner() || !GetOwner()->HasAuthority() || State.IsNone() || !FMath::IsFinite(Multiplier))
	{
		return;
	}

	//1 이상은 줄이는 효과가 없으므로 상태 자체를 지움
	if (Multiplier >= 1.0f)
	{
		StateRecoveryMultipliers.Remove(State);
	}
	else
	{
		StateRecoveryMultipliers.Add(State, FMath::Max(0.0f, Multiplier));
	}
	RefreshRecoveryMultiplier();
}

void UYKStaminaComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	//에디터 입력 제한과 별개로 실행 시에도 잘못된 설정값을 보정함
	MaxStamina = FMath::IsFinite(MaxStamina) ? FMath::Max(1.0f, MaxStamina) : 100.0f;
	StaminaRecoveryRate = FMath::IsFinite(StaminaRecoveryRate) ? FMath::Max(0.0f, StaminaRecoveryRate) : 20.0f;
	ExhaustedRecoveryMultiplier = FMath::IsFinite(ExhaustedRecoveryMultiplier) ? FMath::Max(1.0f, ExhaustedRecoveryMultiplier) : 2.0f;
	CurrentStamina = MaxStamina;
}

void UYKStaminaComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!GetOwner() || !GetOwner()->HasAuthority() || bIsConsumingStamina || bIsRecoveryBlocked)
	{
		SetComponentTickEnabled(false);
		return;
	}

	//고갈 회복은 가득 차거나 다음 유료 소비에 성공할 때까지 유지함
	RefreshRecoveryMultiplier();
	const float ExhaustedMultiplier = bRecoveringFromExhaustion ? ExhaustedRecoveryMultiplier : 1.0f;
	CurrentStamina = FMath::Min(MaxStamina, CurrentStamina + StaminaRecoveryRate * RecoveryMultiplier * ExhaustedMultiplier * DeltaTime);

	if (CurrentStamina >= MaxStamina)
	{
		bRecoveringFromExhaustion = false;
	}
	UpdateRecoveryTick();
}

void UYKStaminaComponent::UpdateRecoveryTick()
{
	SetComponentTickEnabled(GetOwner() && GetOwner()->HasAuthority() && !bIsConsumingStamina && !bIsRecoveryBlocked
		&& CurrentStamina < MaxStamina && StaminaRecoveryRate > 0.0f);
}

void UYKStaminaComponent::RefreshRecoveryMultiplier()
{
	if (TimedRecoveryMultiplier < 1.0f && GetWorld() && GetWorld()->GetTimeSeconds() >= TimedRecoveryEndTime)
	{
		TimedRecoveryMultiplier = 1.0f;
	}

	float NewMultiplier = TimedRecoveryMultiplier;
	for (const TPair<FName, float>& Pair : StateRecoveryMultipliers)
	{
		NewMultiplier *= Pair.Value;
	}
	RecoveryMultiplier = NewMultiplier;
}

void UYKStaminaComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	//개인 수치이므로 이 캐릭터를 소유한 클라이언트에만 전달함
	DOREPLIFETIME_CONDITION(UYKStaminaComponent, MaxStamina, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKStaminaComponent, CurrentStamina, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UYKStaminaComponent, RecoveryMultiplier, COND_OwnerOnly);
}
