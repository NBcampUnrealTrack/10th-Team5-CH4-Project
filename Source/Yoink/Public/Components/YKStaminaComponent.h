#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKStaminaComponent.generated.h"

struct FYKCharacterStatsRow;

//행동 종류와 관계없이 스태미나 소비와 회복을 관리함
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKStaminaComponent();

	//DT_CharacterStats 행 값을 적용함. 캐릭터가 PostInitializeComponents에서 부름
	void ApplyCharacterStats(const FYKCharacterStatsRow& Stats);

	UFUNCTION(BlueprintPure, Category = "Stamina")
	float GetCurrentStamina() const;

	UFUNCTION(BlueprintPure, Category = "Stamina")
	float GetMaxStamina() const;

	//조회만 수행하며 실제 소비 성공 여부는 TryConsumeStamina로 판단함
	UFUNCTION(BlueprintPure, Category = "Stamina")
	bool CanConsumeStamina(float Amount) const;

	//서버에서 비용 전부를 지불할 수 있을 때만 차감함. 클라이언트 RPC가 아님
	bool TryConsumeStamina(float Amount);

	// 서버에서 스테미나를 회복함. 최대 스테미나를 초과하지 않음
	bool RestoreStamina(float Amount);

	//지속 행동의 시작/종료 시 서버에서 호출함. 소모 중에는 회복하지 않음
	void SetStaminaConsumptionActive(bool bActive);

	//고갈 후 키 해제 대기처럼 소비 없이도 회복을 보류해야 하는 경우에 사용함
	void SetStaminaRecoveryBlocked(bool bBlocked);

	//서버에서 호출함. 대시 직후처럼 일정 시간 동안 회복 속도에 배율을 곱함. 다시 호출하면 새 값과 시간으로 덮어씀
	void ApplyTimedRecoveryMultiplier(float Multiplier, float DurationSeconds);

	//서버에서 호출함. 매달리기처럼 켜고 끄는 상태별 회복 배율. 1 이상이면 그 상태를 해제함
	void SetStateRecoveryMultiplier(FName State, float Multiplier);

	//시간제와 상태별 배율을 모두 곱한 값. 고갈 배율은 포함하지 않음. 소유 클라이언트에서도 읽을 수 있음
	UFUNCTION(BlueprintPure, Category = "Stamina")
	float GetRecoveryMultiplier() const { return RecoveryMultiplier; }

private:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void UpdateRecoveryTick();
	//시간제 배율이 끝났는지 확인하고 RecoveryMultiplier를 다시 계산함
	void RefreshRecoveryMultiplier();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "DataTable|Stamina", meta = (AllowPrivateAccess = "true", ClampMin = "1.0"))
	float MaxStamina = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	float CurrentStamina = 0.0f;

	//소모가 멈추면 대기 없이 적용할 초당 회복량
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Stamina", meta = (ClampMin = "0.0"))
	float StaminaRecoveryRate = 20.0f;

	//완전히 고갈된 뒤에는 일반 회복량에 이 배율을 적용함
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Stamina", meta = (ClampMin = "1.0"))
	float ExhaustedRecoveryMultiplier = 2.0f;

	//시간제와 상태별 배율을 곱한 결과. 테스트 UI 표시용으로 소유자에게 복제함
	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Stamina")
	float RecoveryMultiplier = 1.0f;

	float TimedRecoveryMultiplier = 1.0f;
	float TimedRecoveryEndTime = 0.0f;
	TMap<FName, float> StateRecoveryMultipliers;

	bool bIsConsumingStamina = false;
	bool bIsRecoveryBlocked = false;
	bool bRecoveringFromExhaustion = false;
};
