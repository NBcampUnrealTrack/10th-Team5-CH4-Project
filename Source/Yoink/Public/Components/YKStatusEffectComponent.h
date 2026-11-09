#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKStatusEffectComponent.generated.h"

UENUM(BlueprintType)
enum class EYKStatusEffect : uint8
{
	None,
	Ragdoll,
	Frozen,
	Stunned,
	Bound,
	Dancing
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYKOnStatusChanged, EYKStatusEffect, NewStatus);

//캐릭터가 상태이상에 걸리고 회복하는 과정을 관리함
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKStatusEffectComponent();

	//서버에서 호출함. 이미 상태이상이면 무시함. 래그돌은 ApplyRagdoll을 씀
	void ApplyStatus(EYKStatusEffect NewStatus, float Duration);

	//서버에서 호출함. Damage가 클수록 멀리 날아감
	void ApplyRagdoll(const FVector& HitDirection, float Damage);

	EYKStatusEffect GetCurrentStatus() const { return CurrentStatus; }

	//HUD·애니메이션·소리가 상태 변화를 받을 때 씀. 회복하면 None이 옴
	UPROPERTY(BlueprintAssignable, Category = "Status Effect")
	FYKOnStatusChanged OnStatusChanged;

	//상태이상 지속시간에 곱함. 경찰처럼 더 빨리 풀려야 하는 대상은 1보다 작게 둠
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float StatusDurationMultiplier = 1.0f;

private:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_CurrentStatus(EYKStatusEffect PreviousStatus);

	void HandleStatusChanged(EYKStatusEffect PreviousStatus);
	void EnterRagdoll();
	void ExitRagdoll();
	void ClearStatus();

	//시험용 값임. 데미지 1당 수평으로 날아가는 속도임. 단위는 cm/s임
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float LaunchSpeedPerDamage = 12.0f;

	//시험용 값임. 수평 속도에 이 비율을 곱해 위로 띄움
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float LaunchUpRatio = 0.25f;

	//시험용 값임. 쓰러진 뒤 일어나기까지 걸리는 시간임. 단위는 초임
	UPROPERTY(EditDefaultsOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float RagdollRecoverTime = 1.5f;

	//래그돌 물리는 복제되지 않아서 같은 시작 속도를 각 클라이언트에 넘김
	UPROPERTY(Replicated)
	FVector_NetQuantize10 RagdollVelocity;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentStatus)
	EYKStatusEffect CurrentStatus = EYKStatusEffect::None;

	//회복할 때 메시 충돌 설정을 되돌리려고 저장함
	FName MeshCollisionProfile;

	FTimerHandle RecoverTimer;
};
