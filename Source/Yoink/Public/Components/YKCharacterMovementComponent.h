#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "YKCharacterMovementComponent.generated.h"

class UYKStaminaComponent;

//기본 이동 기능을 유지하면서 달리기 입력과 속도 판정을 확장함
UCLASS()
class YOINK_API UYKCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UYKCharacterMovementComponent();

	void SetSprintRequested(bool bRequested);
	bool IsSprintRequested() const;

	UFUNCTION(BlueprintPure, Category = "Sprint")
	bool IsSprinting() const;

private:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Transient)
	TObjectPtr<UYKStaminaComponent> StaminaComponent;

	//기존 MaxWalkSpeed에 곱하며 단위는 배율임
	UPROPERTY(EditDefaultsOnly, Category = "Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	//아이템 운반 중 지상 이동에 적용할 속도 배율
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarrySpeedMultiplier = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Sprint", meta = (ClampMin = "0.0"))
	float SprintStaminaCostPerSecond = 100.0f / 4.2f;

	//이동 입력과 함께 서버에 전달할 의도이며 허용 결과와 구분함
	bool bWantsToSprint = false;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Sprint")
	bool bIsSprinting = false;

	//고갈 후 키를 계속 누르고 있어도 자동으로 달리기를 재시작하지 않음
	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Sprint")
	bool bSprintRequiresRelease = false;
};
