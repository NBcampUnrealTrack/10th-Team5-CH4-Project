#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YKPlayerCharacter.generated.h"

class AHUD;
class UAnimSequence;
class UCanvas;
class AYKBaseItem;
class AYKMeleeWeapon;
class UCameraComponent;
class USpringArmComponent;
class UYKCarryComponent;
class UYKOcclusionComponent;
class UYKSoundComponent;
class UYKStaminaComponent;
class UYKStatusEffectComponent;

//플레이어 몸체 기반 클래스임. 이동·카메라·외형은 여기에 이어서 구현함
UCLASS()
class YOINK_API AYKPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	//캐릭터의 카메라와 공용 스태미나 컴포넌트를 생성함
	AYKPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	void SetSprintRequested(bool bRequested);

	//소유 플레이어의 공격 입력을 서버로 전달함
	void RequestAttack();

	//기존 BP 호출을 유지하기 위해 운반 컴포넌트의 값을 그대로 돌려줌
	UFUNCTION(BlueprintPure, Category = "Interaction")
	AYKBaseItem* GetCarriedItem() const;

	UFUNCTION(Server, Reliable)
	void CTS_Interact();

	//서버에서 호출함. 근접 공격에 맞았을 때의 반응을 피격자 쪽에서 처리하고, 맞았으면 true를 돌려줌
	bool ReceiveMeleeHit();

private:
	UFUNCTION(Client, Unreliable)
	void ClientShowInteractLog(const FString& Message, FColor Color);

	struct FInteractLogLine
	{
		FString Message;
		FColor Color;
	};
	TArray<FInteractLogLine> InteractLogLines;
	FDelegateHandle InteractLogDrawHandle;

	virtual void PawnClientRestart() override;
	FTimerHandle InteractRangeTimer;
	TWeakObjectPtr<AYKBaseItem> LastRangeCandidate;
	void UpdateInteractRangeLog();
	void AppendInteractLog(const FString& Message, FColor Color);
	void DrawInteractLog(AHUD* HUD, UCanvas* Canvas);
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;

	//발소리처럼 경찰이 들을 수 있는 소리를 냄
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sound", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKSoundComponent> SoundComponent;

	//카메라와 플레이어 사이 벽을 뚫어 보이게 함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKOcclusionComponent> OcclusionComponent;

	//서버가 장착 무기와 캐릭터 상태를 확인하고 공격을 처리함
	UFUNCTION(Server, Reliable)
	void CTS_Attack();

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> SwordAttackAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> SwordSlashAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> LightHitAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation", meta = (ClampMin = "0.1"))
	float MeleePlayRate = 0.8f;

	//클립 길이 대비 타격 판정 구간임. 오른손이 빠르게 휘둘러지는 동안 반복해서 판정함
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordAttackHitStartFraction = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordAttackHitEndFraction = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordSlashHitStartFraction = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordSlashHitEndFraction = 0.45f;

	//타격 구간 동안 전방을 다시 훑는 간격임. 단위는 초임
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", Units = "s"))
	float MeleeHitCheckInterval = 1.0f / 30.0f;

	double NextMeleeAttackTime = 0.0;
	double MeleeHitWindowEndTime = 0.0;
	FTimerHandle MeleeHitTimer;
	TWeakObjectPtr<AYKMeleeWeapon> SwingingMeleeWeapon;

	//한 번 휘두르는 동안 이미 맞은 대상임. 같은 대상을 두 번 맞히지 않음
	TArray<TWeakObjectPtr<AActor>> MeleeHitActors;

	void CheckMeleeHit();
	void StopMeleeHitWindow();

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayCombatAnimation(UAnimSequence* Animation, float PlayRate);

	//달리기와 이후 행동들이 함께 사용할 스태미나를 관리함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKStaminaComponent> StaminaComponent;

	//아이템을 소켓에 붙여 운반하고 내려놓는 과정을 관리함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKCarryComponent> CarryComponent;

	//래그돌과 상태이상의 시작·회복을 관리함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Status Effect", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKStatusEffectComponent> StatusEffectComponent;

	//플레이어가 바라볼 화면의 위치·방향과 시야각을 담당함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	//캐릭터를 기준으로 카메라의 거리와 배치 방향을 조절함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> SpringArm;
};
