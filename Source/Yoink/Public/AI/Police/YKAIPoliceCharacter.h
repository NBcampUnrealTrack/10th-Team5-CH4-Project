#pragma once

#include "CoreMinimal.h"
#include "AI/Base/YKAICharacter.h"
#include "Components/YKStatusEffectComponent.h"
#include "YKAIPoliceCharacter.generated.h"

class UAnimMontage;
class UAnimSequence;
class UDecalComponent;
class UMaterialInterface;
class UYKAIPatrolComponent;
class UYKMeleeHitBoxComponent;

//순찰 컴포넌트를 가진 경찰 캐릭터임
UCLASS()
class YOINK_API AYKAIPoliceCharacter : public AYKAICharacter
{
	GENERATED_BODY()

public:
	AYKAIPoliceCharacter();

	//공격 애니메이션을 모든 클라이언트에서 재생함. 맞는 판정은 서버의 공격 판정 박스가 맡음
	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayAttackMontage();

	//서버에서 공격 모션을 틀고 모션이 끝날 때까지 판정을 켬. 이미 공격 중이거나 공격 모션이 없으면 false
	//공격하는 동안 Target 쪽으로 몸을 돌려서 옆으로 걸어 피하지 못하게 함
	bool StartAttack(AActor* Target);

	//공격 모션이 아직 끝나지 않았는지임. BT 공격 Task가 끝낼 시점을 알 때 씀
	bool IsAttacking() const;

private:
	//근접 무기처럼 판정은 서버에서 하는데 서버 화면은 없어서 모든 클라이언트에 맞힌 선을 그림
	UFUNCTION(NetMulticast, Unreliable)
	void MC_DrawAttackDebug(FVector Start, FVector End);

	//공격 모션 길이임. 애셋 자체의 RateScale과 AttackPlayRate도 반영함
	float GetAttackLength() const;

	//판정 박스를 끄고 맞힌 대상 목록을 비우고 대상 쪽으로 돌던 걸 멈춤
	void EndAttackHit();

	//판정 박스에 닿은 플레이어를 날림. 한 번 공격할 때 같은 대상은 한 번만 맞힘
	void OnAttackHit(AActor* OtherActor);

	//공격을 시작한 순간의 대상 위치 앞까지 돌진함. 이미 붙어 있으면 움직이지 않음
	void LungeToTarget(const AActor* Target);

	//공격 판정 범위임. 왼손 주먹에 맞춰 LeftHand 뼈에 붙임. 크기·위치는 BP에서 주먹에 맞춤. 공격하는 동안 서버에서만 켬
	UPROPERTY(VisibleAnywhere, Category = "Police|Attack")
	TObjectPtr<UYKMeleeHitBoxComponent> AttackHitCollision;

	//시험용 값임. 공격을 시작하고 대상 앞까지 돌진하는 시간임. 짧을수록 빨리 붙음
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack", meta = (ClampMin = "0.05"))
	float AttackLungeDuration = 0.25f;

	//시험용 값임. 공격 모션 재생 속도. 공격이 끝나는 시간도 같이 빨라짐
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack", meta = (ClampMin = "0.1"))
	float AttackPlayRate = 1.0f;

	//시험용 값임. 무기 등급 중간 기준이고 클수록 멀리 날아감
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack", meta = (ClampMin = "0.0"))
	float AttackDamage = 50.0f;

	//이번 공격에서 이미 맞힌 대상임
	TSet<TWeakObjectPtr<AActor>> AttackHitActors;

	//모션이 끝날 때 판정을 끄는 타이머임
	FTimerHandle AttackHitTimer;

	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;

	//서버에서 상태이상 동안 행동 트리를 멈춰 공격과 추격을 막음
	UFUNCTION()
	void HandleStatusChanged(EYKStatusEffect NewStatus);

	//플레이어 무기에 맞으면 경찰도 같은 상태이상에 걸림
	UPROPERTY(VisibleAnywhere, Category = "Police|Status")
	TObjectPtr<UYKStatusEffectComponent> StatusEffectComponent;

	//속도를 보고 임시 대기·달리기 애니메이션을 바꿈
	virtual void Tick(float DeltaSeconds) override;

	//페이즈를 읽어 낮밤이 바뀌었을 때만 적용함
	void UpdateDayNight();

	//시야 데칼은 모든 기기에서, 시야 판정은 서버에서 바꿈
	void ApplyDayNight();

	//바닥에 투사할 범위 데칼을 만듦
	UDecalComponent* CreateRangeDecal(FName Name);

	//데칼 크기와 색, 부채꼴 각도를 바꿈. HalfAngle이 180이면 원임
	void SetRangeDecal(UDecalComponent* Decal, const FLinearColor& Color, float Radius, float HalfAngle) const;

	//거리·소리 범위를 눈으로 확인할 때 켬. 시야는 밤에 항상 보임
	UPROPERTY(EditAnywhere, Category = "Police|Debug")
	bool bShowDetectionRange = false;

	//데칼을 하나씩 끄는 칸임. 켜져 있으면 위 규칙대로 보이고, 끄면 그 데칼만 안 보임
	UPROPERTY(EditAnywhere, Category = "Police|Debug")
	bool bShowSightDecal = true;

	UPROPERTY(EditAnywhere, Category = "Police|Debug")
	bool bShowDistanceDecal = true;

	UPROPERTY(EditAnywhere, Category = "Police|Debug")
	bool bShowHearingDecal = true;

	//Color, HalfAngle 파라미터를 가진 데칼 머티리얼임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Debug")
	TObjectPtr<UMaterialInterface> DetectionDecalMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Police|Debug")
	TObjectPtr<UDecalComponent> SightDecal;

	UPROPERTY(VisibleAnywhere, Category = "Police|Debug")
	TObjectPtr<UDecalComponent> DistanceDecal;

	UPROPERTY(VisibleAnywhere, Category = "Police|Debug")
	TObjectPtr<UDecalComponent> HearingDecal;

	//레벨에 놓은 경찰마다 순찰 지점을 넣을 수 있게 UPROPERTY로 노출함
	UPROPERTY(VisibleAnywhere, Category = "Police|Patrol")
	TObjectPtr<UYKAIPatrolComponent> PatrolComponent;

	//공격 애니메이션 칸임. 비어 있으면 재생 없이 판정만 함
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	//임시 애니메이션임. 경찰 메시가 확정되면 AnimBP로 바꿈
	UPROPERTY(EditDefaultsOnly, Category = "Police|Animation")
	TObjectPtr<UAnimSequence> IdleAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Police|Animation")
	TObjectPtr<UAnimSequence> RunAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Police|Animation")
	TObjectPtr<UAnimSequence> AttackAnimation;

	//주변 살피기 Task 동안 멈춰 있을 때 트는 모션임. 비어 있으면 IdleAnimation을 씀
	UPROPERTY(EditDefaultsOnly, Category = "Police|Animation")
	TObjectPtr<UAnimSequence> LookAroundAnimation;

	//같은 애니메이션을 매 프레임 다시 틀지 않으려고 저장함
	const UAnimSequence* CurrentAnimation = nullptr;

	//공격 동작이 끝나기 전에 대기·달리기로 덮어쓰지 않게 함
	float AttackAnimationEndTime = 0.0f;

	//시험용 값임. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Sight", meta = (ClampMin = "0.0"))
	float DaySightRadius = 2000.0f;

	//시험용 값임. 정면에서 한쪽으로 보는 각도임. 단위는 도임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Sight", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float DaySightAngle = 75.0f;

	//시험용 값임. 손전등이 닿는 거리도 이 값을 씀. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Sight", meta = (ClampMin = "0.0"))
	float NightSightRadius = 800.0f;

	//시험용 값임. 손전등 각도도 이 값을 씀. 단위는 도임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Sight", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float NightSightAngle = 35.0f;

	//페이즈가 없는 시험 맵에서 밤을 확인할 때 켬
	UPROPERTY(EditAnywhere, Category = "Police|Sight")
	bool bTestNight = false;

	bool bIsNight = false;

	FTimerHandle DayNightTimer;
};
