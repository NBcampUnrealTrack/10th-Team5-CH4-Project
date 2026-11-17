#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKCarryComponent.generated.h"

class ACharacter;
class AYKBaseItem;
enum class EYKStatusEffect : uint8;
struct FYKCharacterStatsRow;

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

//직접 내려놓을 때 무기가 아닌 아이템을 어떻게 놓을지 고름. 무기는 항상 물리로 떨어뜨림
UENUM()
enum class EYKItemPlaceMode : uint8
{
	//앞쪽 바닥에 바로 놓음
	Place UMETA(DisplayName = "Place (Original)"),
	//무기처럼 캐릭터 속도를 이어받아 물리로 떨어뜨림
	DropLikeWeapon UMETA(DisplayName = "Drop Like Weapon"),
	//캐릭터 속도에 앞쪽·위쪽 속도를 더해 던짐
	Throw UMETA(DisplayName = "Throw")
};

//줍기 시간이 있는 아이템을 누르고 있는 동안의 진행 상태. 소유 클라이언트가 진행률을 그릴 수 있게 한 번에 복제함
USTRUCT()
struct FYKPickupProgress
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AYKBaseItem> Item;

	//서버 월드 시간 기준 시작 시각과 걸리는 시간이며 단위는 초임
	UPROPERTY()
	float StartTime = 0.0f;

	UPROPERTY()
	float Duration = 0.0f;

	//true면 줍기가 아니라 들고 있는 아이템을 먹는 중임
	UPROPERTY()
	bool bUse = false;
};

//캐릭터가 아이템을 메시 소켓에 붙여 운반하고 내려놓는 과정을 관리함. 운반 상태는 서버에서만 바꿈
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKCarryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKCarryComponent();

	//DT_CharacterStats 행 값을 적용함. 캐릭터가 PostInitializeComponents에서 부름
	void ApplyCharacterStats(const FYKCharacterStatsRow& Stats);

	//마지막에 든 아이템을 돌려줌. 내려놓기·사용·공격이 이 아이템을 대상으로 함. 운반 중이 아니면 nullptr임
	UFUNCTION(BlueprintPure, Category = "Carry")
	AYKBaseItem* GetCarriedItem() const;

	//든 순서대로 모든 운반 아이템을 돌려줌. 0번이 머리, 1번이 왼쪽, 2번이 오른쪽 칸임
	const TArray<TObjectPtr<AYKBaseItem>>& GetCarriedItems() const { return CarriedItems; }

	//한 번에 들 수 있는 최대 개수임. 운반 소켓 수와 같음
	int32 GetMaxCarryCount() const { return CarrySocketNames.Num(); }

	bool IsCarrying() const;
	float GetGroundSpeedMultiplier() const;
	bool AllowsWallJump() const;

	//무기는 다른 아이템과 함께 들 수 없고, 일반 아이템은 빈 칸이 있어야 들 수 있음
	bool CanCarry(const AYKBaseItem* Item) const;

	//들고 있으면 붙어 있는 소켓, 아니면 새로 들 때 붙을 소켓 이름을 돌려줌
	FName GetCarrySocketName(const AYKBaseItem* Item) const;

	//먹을 수 있는 아이템인지 확인함
	static bool IsUsableItem(const AYKBaseItem* Item);

	//들고 있는 먹을 수 있는 아이템 중 마지막에 든 것을 돌려줌. 없으면 nullptr임
	AYKBaseItem* FindUsableItem() const;

	//소유 캐릭터의 메시에 운반 소켓이 있는지 확인함
	bool HasCarrySocket(FName SocketName) const;

	//캐릭터 캡슐과 상호작용 영역이 겹치는 아이템 중 가장 가까운 것을 찾음
	AYKBaseItem* FindPickupCandidate() const;

	//서버에서 호출함. 소켓에 붙었을 때만 아이템 상태를 운반 중으로 바꿈
	bool TryCarry(AYKBaseItem* Item);

	//서버에서 호출함. 줍기 시간이 없으면 바로 들고, 있으면 진행을 시작함. 결과는 OnPickupFinished로 알림
	//HeldSeconds는 키를 누른 뒤 이미 지난 시간이며, 진행은 누른 순간부터 센 것으로 계산함
	void BeginPickup(AYKBaseItem* Item, float HeldSeconds = 0.0f);

	//서버에서 호출함. 키를 떼면 진행 중인 줍기를 취소함
	void CancelPickup();

	//서버에서 호출함. 들고 있는 아이템을 UseSeconds 동안 먹기 시작함. 결과는 OnPickupFinished로 알림
	void BeginUse(AYKBaseItem* Item, float HeldSeconds = 0.0f);

	//아이템을 줍거나 먹는 데 걸리는 시간이며 단위는 초임. 화면에서 진행을 미리 그릴 때도 씀
	float GetPickupSeconds(const AYKBaseItem* Item) const;
	float GetUseSeconds() const { return UseSeconds; }

	//줍기 또는 먹기 진행률을 0~1로 돌려줌. 진행 중이 아니면 음수임
	float GetPickupProgress() const;

	//진행 중인 것이 먹기인지 알려줌
	bool IsUsingItem() const { return PickupProgress.bUse; }

	//줍기나 먹기가 끝나거나 취소됐을 때 서버에서 알림. 아이템, 먹기 여부, 성공 여부를 넘김
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FYKPickupFinished, AYKBaseItem*, bool, bool);
	FYKPickupFinished OnPickupFinished;

	//서버에서 호출함. 직접 내려놓기는 마지막에 든 아이템 하나, 정리와 쓰러짐은 모든 아이템을 놓음
	bool ReleaseCarriedItem(EYKItemReleaseReason Reason);

	//서버에서 호출함. 마지막에 든 아이템 하나만 놓음. 주먹에 맞아 떨어뜨릴 때처럼 바닥이 없어도 떨어뜨려야 하면 Ragdoll 이유를 씀
	bool ReleaseLastCarriedItem(EYKItemReleaseReason Reason);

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
	void OnRep_CarriedItems(const TArray<AYKBaseItem*>& PreviousItems);

	//아이템 하나를 이유에 맞게 놓고 운반 목록에서 뺌
	bool ReleaseItem(AYKBaseItem* Item, EYKItemReleaseReason Reason);

	//소켓에 붙임. 일반 운반물은 세운 방향을 유지하고 밑면 중앙을 소켓에 맞춤
	bool AttachToCarrySocket(AYKBaseItem* Item, FName SocketName) const;

	//중간 칸의 아이템이 빠지면 남은 아이템을 앞 칸부터 다시 붙임
	void ReattachCarriedItems();

	//목록이 바뀐 뒤 복제와 충돌 무시 관계를 갱신함
	void CommitCarriedItems(const TArray<AYKBaseItem*>& PreviousItems);

	//먹을 아이템을 마지막으로 옮긴 뒤 UseItem을 호출함
	bool UseCarriedItem(AYKBaseItem* Item);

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

	UPROPERTY(ReplicatedUsing = OnRep_CarriedItems)
	TArray<TObjectPtr<AYKBaseItem>> CarriedItems;

	UPROPERTY(ReplicatedUsing = OnRep_PickupProgress)
	FYKPickupProgress PickupProgress;

	FTimerHandle PickupTimer;

	//줍는 동안 범위를 벗어났는지와 끝났는지를 짧은 간격으로 확인함
	void UpdatePickup();

	//[같이 훔치기] 혼자 주울 때 걸리는 시간과, 이 아이템을 줍기 시작한 서버 시각. 같은 아이템을 먼저 누른 사람이 앞장섬
	float PickupBaseSeconds = 0.0f;
	double PickupJoinTime = 0.0;

	//같은 팀이 같은 아이템을 줍는 중이면 진행을 공유함. 앞장선 사람이 인원에 맞춰 속도를 바꾸고, 나머지는 그 진행을 그대로 따라감
	//나를 포함해 같은 아이템을 줍는 같은 팀 목록을 돌려줌. 앞장선 사람이 맨 앞임
	void GetCoopPickupGroup(TArray<UYKCarryComponent*>& OutGroup) const;
	bool IsCoopPickupValid() const;

	//같은 팀 인원이 n명일 때 줍기 속도 배율 = n^CoopPickupExponent. 1이면 인원수만큼, 작을수록 한 명 더 올 때 효과가 줄어듦
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CoopPickupExponent = 0.75f;
	void FinishPickup(bool bComplete);
	float GetServerTime() const;

	//일반 아이템을 붙일 소켓을 드는 순서대로 둠. 머리, 왼쪽 옆구리, 오른쪽 옆구리 순이며 개수가 최대 운반 수임
	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	TArray<FName> CarrySocketNames = { TEXT("Carry_Head"), TEXT("Carry_Left"), TEXT("Carry_Right") };

	//든 일반 아이템 무게 합계 1당 줄어드는 지상 이동 속도 비율. 무기는 적용하지 않음
	//배율 = max(CarryMinSpeedMultiplier, 1 - 무게 합계 × CarrySpeedLossPerWeight). 예: 0.01이면 무게 20인 금고 하나에 80%
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarrySpeedLossPerWeight = 0.01f;

	//아무리 무거워도 이 배율보다 느려지지 않음
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarryMinSpeedMultiplier = 0.4f;

	//먹을 수 있는 아이템을 길게 눌러 먹는 데 걸리는 시간이며 단위는 초임
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0"))
	float UseSeconds = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FName WeaponSocketName = TEXT("Weapon_R");

	//[테스트] 놓는 방식을 비교하려고 둠. 정해지면 선택한 방식만 남김
	UPROPERTY(EditDefaultsOnly, Category = "Test")
	EYKItemPlaceMode PlaceMode = EYKItemPlaceMode::DropLikeWeapon;

	//던질 때 캐릭터 속도에 더할 앞쪽·위쪽 속도이며 단위는 cm/s임
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "PlaceMode == EYKItemPlaceMode::Throw", ClampMin = "0.0"))
	float ThrowForwardSpeed = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "PlaceMode == EYKItemPlaceMode::Throw", ClampMin = "0.0"))
	float ThrowUpSpeed = 40.0f;

	//[테스트] 직접 내려놓을 때 물려받는 캐릭터 속도의 비율. 방향은 유지하고 세기만 줄이며 쓰러질 때는 적용하지 않음
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (ClampMin = "0.0"))
	float DropVelocityScale = 0.5f;

	//[테스트] 0보다 크면 모든 일반 아이템의 줍기 시간을 이 값으로 덮어씀. 0이면 아이템 데이터 테이블의 줍는 시간을 씀. 단위는 초
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (ClampMin = "0.0"))
	float TestPickupSeconds = 0.0f;


	//아이템 UI관련
	// 줍기 진행 상태가 클라이언트에 복제되었을 때 호출
	UFUNCTION()
	void OnRep_PickupProgress();

	// 아이템 위 진행률 UI 갱신
	void UpdatePickupWidget();

	// 진행률 UI 갱신 타이머
	FTimerHandle PickupWidgetTimer;

	// 현재 진행률 UI를 표시하고 있는 아이템
	UPROPERTY(Transient)
	TObjectPtr<AYKBaseItem> DisplayedPickupItem;
	//무기 줍기 시간이며 단위는 초임. 줍자마자 때리는 것을 막으면서 싸움 흐름은 크게 끊기지 않게 짧게 둠. 0이면 바로 듦
	//기본값 0.4초는 E 길게 누르기 확정(0.3초)과 링이 진해지는 시간(0.1초)을 더한 값이라, 링이 다 진해질 때 손에 들림
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0"))
	float WeaponPickupSeconds = 0.4f;

	//상대 팀 아지트 안에 있는 물건은 가치와 상관없이 이 시간이 걸림. 기획: 상대 아지트 물건 전부 3초. 단위는 초
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Carry", meta = (ClampMin = "0.0"))
	float EnemyDepositPickupSeconds = 3.0f;

	//물건이 줍는 사람과 다른 팀의 아지트 안에 있는지 확인함
	bool IsInEnemyDeposit(const AYKBaseItem* Item) const;
};
