#pragma once

#include "CoreMinimal.h"
#include "AI/Base/YKAICharacter.h"
#include "Components/YKStatusEffectComponent.h"
#include "YKAIPoliceCharacter.generated.h"

class UAnimMontage;
class UAnimSequence;
class UDecalComponent;
class UMaterialInterface;
class USpotLightComponent;
class UStaticMeshComponent;
class UYKAIPatrolComponent;

//순찰 컴포넌트를 가진 경찰 캐릭터임
UCLASS()
class YOINK_API AYKAIPoliceCharacter : public AYKAICharacter
{
	GENERATED_BODY()

public:
	AYKAIPoliceCharacter();

	//공격 애니메이션을 모든 클라이언트에서 재생함. 맞는 판정은 서버의 공격 Task가 맡음
	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayAttackMontage();

private:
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

	//손전등은 모든 기기에서, 시야는 서버에서 바꿈
	void ApplyDayNight();

	//바닥에 투사할 범위 데칼을 만듦
	UDecalComponent* CreateRangeDecal(FName Name);

	//데칼 크기와 색, 부채꼴 각도를 바꿈. HalfAngle이 180이면 원임
	void SetRangeDecal(UDecalComponent* Decal, const FLinearColor& Color, float Radius, float HalfAngle) const;

	//거리·소리 범위를 눈으로 확인할 때 켬. 시야는 밤에 항상 보임
	UPROPERTY(EditAnywhere, Category = "Police|Debug")
	bool bShowDetectionRange = false;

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

	//경찰봉을 넣을 칸임. BP에서 메시를 지정함
	UPROPERTY(VisibleAnywhere, Category = "Police|Attack")
	TObjectPtr<UStaticMeshComponent> BatonMesh;

	//경찰봉을 붙일 메시 소켓 이름임. 비어 있으면 메시 기준점에 붙음
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack")
	FName BatonSocketName;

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

	//같은 애니메이션을 매 프레임 다시 틀지 않으려고 저장함
	const UAnimSequence* CurrentAnimation = nullptr;

	//공격 동작이 끝나기 전에 대기·달리기로 덮어쓰지 않게 함
	float AttackAnimationEndTime = 0.0f;

	//가슴에 붙이는 손전등 모양임. BP에서 메시를 지정함
	UPROPERTY(VisibleAnywhere, Category = "Police|Sight")
	TObjectPtr<UStaticMeshComponent> FlashlightMesh;

	//손전등을 붙일 소켓이나 본 이름임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Sight")
	FName FlashlightSocketName = TEXT("Spine1");

	//빛은 시야 판정과 맞게 캡슐 방향을 따라감
	//밤에만 켜서 경찰이 보는 방향을 플레이어에게 보여 줌
	UPROPERTY(VisibleAnywhere, Category = "Police|Sight")
	TObjectPtr<USpotLightComponent> Flashlight;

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
