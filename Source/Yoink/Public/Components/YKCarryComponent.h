#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKCarryComponent.generated.h"

class ACharacter;
class AYKBaseItem;
enum class EYKStatusEffect : uint8;

//운반 중인 아이템을 내려놓는 이유임. 이유에 따라 놓는 위치와 물리 처리가 달라짐
enum class EYKItemReleaseReason : uint8
{
	//플레이어가 직접 내려놓음. 놓을 바닥이 없으면 실패함
	Place,
	//조작 해제·파괴 시 정리함. 놓을 바닥이 없으면 현재 위치에 놓음
	Cleanup,
	//쓰러질 때 부착 위치에서 분리해 물리로 떨어뜨림
	Ragdoll
};

//캐릭터가 아이템을 메시 소켓에 붙여 운반하고 내려놓는 과정을 관리함. 운반 상태는 서버에서만 바꿈
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKCarryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKCarryComponent();

	//현재 운반 중인 아이템을 돌려줌. 운반 중이 아니면 nullptr임
	UFUNCTION(BlueprintPure, Category = "Carry")
	AYKBaseItem* GetCarriedItem() const;

	bool IsCarrying() const;
	float GetGroundSpeedMultiplier(float ItemSpeedMultiplier) const;
	bool AllowsWallJump() const;

	//아이템을 붙이는 캐릭터 메시 소켓 이름을 돌려줌
	FName GetCarrySocketName(const AYKBaseItem* Item) const;

	//소유 캐릭터의 메시에 운반 소켓이 있는지 확인함
	bool HasCarrySocket(FName SocketName) const;

	//캐릭터 캡슐과 상호작용 영역이 겹치는 아이템 중 가장 가까운 것을 찾음
	AYKBaseItem* FindPickupCandidate() const;

	//서버에서 호출함. 소켓에 붙었을 때만 아이템 상태를 운반 중으로 바꿈
	bool TryCarry(AYKBaseItem* Item);

	//서버에서 호출함. 이유에 따라 바닥에 놓거나 물리로 떨어뜨림
	bool ReleaseCarriedItem(EYKItemReleaseReason Reason);

	// 서버에서 호출함. 운반 중인 아이템을 소비하고 제거함
	bool ConsumeCarriedItem(AYKBaseItem* Item);

	// 서버에서 호출함. 운반 중인 아이템을 반납하고 점수를 반환함
	bool DepositCarriedItem(int32 TeamID, int32& OutItemValue);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	//운반 중인 아이템과 캐릭터 이동이 서로 막지 않도록 모든 참가자에서 무시 대상을 맞춤
	UFUNCTION()
	void OnRep_CarriedItem(AYKBaseItem* PreviousItem);

	//쓰러질 때 들고 있던 아이템을 같은 경로로 떨어뜨림
	UFUNCTION()
	void HandleStatusChanged(EYKStatusEffect NewStatus);

	//아이템 밑면이 캐릭터 앞의 걸을 수 있는 바닥에 닿는 위치를 구함
	bool FindDropTransform(AYKBaseItem* Item, FTransform& OutTransform) const;

	//분리한 아이템에 물리를 켜고 쓰러진 캐릭터의 속도로 떨어뜨림. 멈추면 다시 주울 수 있음
	void LaunchDroppedItem(AYKBaseItem* Item, const FVector& Velocity);

	//떨어뜨린 아이템이 바닥에 처음 닿으면 1초 뒤에 물리를 끄도록 예약함
	UFUNCTION()
	void HandleDroppedItemHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	ACharacter* GetOwnerCharacter() const;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedItem)
	TObjectPtr<AYKBaseItem> CarriedItem;

	//아이템을 붙일 캐릭터 메시 소켓 이름임
	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FName CarrySocketName = TEXT("Carry_Head");

	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FName WeaponSocketName = TEXT("Weapon_R");
};
