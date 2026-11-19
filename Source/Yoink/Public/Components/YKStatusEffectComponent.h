#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/YKDataTables.h"
#include "YKStatusEffectComponent.generated.h"

class ACharacter;
class UAnimMontage;
class UDataTable;
class UNiagaraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYKOnStatusChanged, EYKStatusEffect, NewStatus);

//캐릭터가 상태이상에 걸리고 회복하는 과정을 관리함
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKStatusEffectComponent();

	//서버에서 호출함. 이미 상태이상이면 무시함. 지속시간은 DT_YKStatusEffect에서 읽음. 래그돌은 ApplyRagdoll을 씀
	void ApplyStatus(EYKStatusEffect NewStatus);

	//서버에서 호출함. 표 대신 지속시간을 직접 줌. 표에 행이 없는 상태(감전)도 걸 수 있음. 이미 상태이상이면 무시함
	void ApplyStatusFor(EYKStatusEffect NewStatus, float Duration);

	//서버에서 호출함. Damage가 클수록 멀리 날아감. bUseRagdollPhysics가 꺼져 있으면 Damage에 비례한 시간 동안 피격 모션만 재생함
	void ApplyRagdoll(const FVector& HitDirection, float Damage);

	EYKStatusEffect GetCurrentStatus() const { return CurrentStatus; }

	//HUD·애니메이션·소리가 상태 변화를 받을 때 씀. 회복하면 None이 옴
	UPROPERTY(BlueprintAssignable, Category = "Status Effect")
	FYKOnStatusChanged OnStatusChanged;

	//상태이상 지속시간에 곱함. 경찰처럼 더 빨리 풀려야 하는 대상은 1보다 작게 둠
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float StatusDurationMultiplier = 1.0f;

	//끄면 래그돌에 걸려도 물리로 쓰러지지 않고 StatusMontages의 Ragdoll 모션을 제자리에서 재생함
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect")
	bool bUseRagdollPhysics = true;

	//뼈대가 달라서 각 캐릭터 BP에서 자기 모션을 지정함. 래그돌은 bUseRagdollPhysics를 끈 대상만 씀
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect|Animation")
	TMap<EYKStatusEffect, TObjectPtr<UAnimMontage>> StatusMontages;

private:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_CurrentStatus(EYKStatusEffect PreviousStatus);

	void HandleStatusChanged(EYKStatusEffect PreviousStatus);
	void EnterRagdoll();
	void ExitRagdoll();
	void ClearStatus();

	//이전 상태 파티클을 끄고 지금 상태 파티클을 띄움. 서버·클라이언트가 각자 상태가 바뀔 때 부름
	void RefreshStatusParticle();

	//이전 상태 모션을 멈추고 지금 상태 모션을 재생함
	void RefreshStatusMontage(ACharacter* Character);

	//상태 이름과 같은 행을 찾음. 없으면 경고를 남기고 nullptr을 돌려줌
	const FYKStatusEffectRow* FindStatusRow(EYKStatusEffect Status) const;

	//상태이상별 지속시간·날아가는 값을 담은 표임
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect")
	TObjectPtr<UDataTable> StatusEffectTable;

	//래그돌 물리는 복제되지 않아서 같은 시작 속도를 각 클라이언트에 넘김
	UPROPERTY(Replicated)
	FVector_NetQuantize10 RagdollVelocity;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentStatus)
	EYKStatusEffect CurrentStatus = EYKStatusEffect::None;

	//회복할 때 메시 충돌 설정을 되돌리려고 저장함
	FName MeshCollisionProfile;

	FTimerHandle RecoverTimer;

	//지금 띄워 둔 상태이상 파티클임. 회복하면 끔
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> StatusParticle;

	//회복할 때 상태 모션만 멈추려고 저장함
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveStatusMontage;
};
