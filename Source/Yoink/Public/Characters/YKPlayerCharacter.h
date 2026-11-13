#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YKPlayerCharacter.generated.h"

class AHUD;
class UAnimSequence;
class UCanvas;
class AYKBaseItem;
class AYKBaseWeapon;
class AYKMeleeWeapon;
class AYKRangedWeapon;
enum class EYKStatusEffect : uint8;
enum class EYKTestSpeedGaugeStyle : uint8; //[테스트 UI] 제거 시 삭제
class UCameraComponent;
class USpringArmComponent;
class UYKCarryComponent;
class UYKOcclusionComponent;
class UYKSoundComponent;
class UYKStaminaComponent;
class UYKStatusEffectComponent;

USTRUCT()
struct FYKTeamPalette
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Team Appearance", meta = (HideAlphaChannel))
	FLinearColor OutfitColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Team Appearance", meta = (HideAlphaChannel))
	FLinearColor BeltColor = FLinearColor::FromSRGBColor(FColor(100, 65, 49));

	UPROPERTY(EditAnywhere, Category = "Team Appearance", meta = (HideAlphaChannel))
	FLinearColor ScarfColor = FLinearColor::White;
};

//플레이어 몸체 기반 클래스임. 이동·카메라·외형은 여기에 이어서 구현함
//[테스트 UI] Test 카테고리를 디테일 창 위쪽에 보이게 함. 제거 시 meta도 삭제
UCLASS(meta = (PrioritizeCategories = "Test"))
class YOINK_API AYKPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	//캐릭터의 카메라와 공용 스태미나 컴포넌트를 생성함
	AYKPlayerCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void SetSprintRequested(bool bRequested);

	//클라이언트에서 확인한 팀 번호로 이 캐릭터의 옷 색을 적용함
	UFUNCTION(BlueprintCallable, Category = "Team Appearance")
	void ApplyTeamAppearance(int32 TeamId);

	//소유 플레이어의 공격 입력을 서버로 전달함
	void RequestAttack();

	//기존 BP 호출을 유지하기 위해 운반 컴포넌트의 값을 그대로 돌려줌
	UFUNCTION(BlueprintPure, Category = "Interaction")
	AYKBaseItem* GetCarriedItem() const;

	//상호작용 키를 길게 누르기 시작함. 주울 아이템이 있으면 줍고, 없으면 들고 있는 먹을 수 있는 아이템을 먹음
	UFUNCTION(Server, Reliable)
	void CTS_Interact();

	//상호작용 키를 짧게 눌렀다 뗌. 마지막에 든 아이템을 내려놓음
	UFUNCTION(Server, Reliable)
	void CTS_InteractTap();

	//길게 누르던 상호작용 키를 뗌. 진행 중인 줍기나 먹기를 취소함
	UFUNCTION(Server, Reliable)
	void CTS_InteractReleased();

	//명중한 플레이어가 확인된 뒤 서버에서 호출할 피격 반응
	bool ReceiveMeleeHit();

private:
	virtual void PossessedBy(AController* NewController) override;

	// 조종 시작 시 배정된 팀을 외형에만 사용하며, 늦게 접속한 클라이언트에도 전달함
	UPROPERTY(ReplicatedUsing = OnRep_AppearanceTeamId)
	int32 AppearanceTeamId = INDEX_NONE;

	UFUNCTION()
	void OnRep_AppearanceTeamId();

	UPROPERTY(EditDefaultsOnly, Category = "Mesh|Team Appearance", meta = (DisplayName = "Team0"))
	FYKTeamPalette Team0Palette;

	UPROPERTY(EditDefaultsOnly, Category = "Mesh|Team Appearance", meta = (DisplayName = "Team1"))
	FYKTeamPalette Team1Palette;

	UPROPERTY(EditDefaultsOnly, Category = "Mesh|Team Appearance", meta = (DisplayName = "Team2"))
	FYKTeamPalette Team2Palette;

	UFUNCTION(Client, Unreliable)
	void ClientShowInteractLog(const FString& Message, FColor Color);

	struct FInteractLogLine
	{
		FString Message;
		FColor Color;
		double AddedTime = 0.0;
	};
	TArray<FInteractLogLine> InteractLogLines;
	FDelegateHandle InteractLogDrawHandle;

	virtual void PawnClientRestart() override;
	FTimerHandle InteractRangeTimer;
	TWeakObjectPtr<AYKBaseItem> LastRangeCandidate;
	void UpdateInteractRangeLog();
	void AppendInteractLog(const FString& Message, FColor Color);

	//줍기가 끝나거나 취소됐을 때 결과를 기록함
	void HandlePickupFinished(AYKBaseItem* Item, bool bUse, bool bSuccess);
	void ReportInteractResult(const FString& Message, bool bSuccess);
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

	//각 클립에서 무기의 공격을 요청할 시점. 0은 시작, 1은 끝을 뜻함
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordAttackHitFraction = 0.475f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float SwordSlashHitFraction = 0.375f;

	double NextMeleeAttackTime = 0.0;
	FTimerHandle MeleeHitTimer;
	void PerformMeleeAttack(TWeakObjectPtr<AYKMeleeWeapon> ExpectedWeapon);

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayCombatAnimation(UAnimSequence* Animation, float PlayRate);

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Ranged")
	TObjectPtr<UAnimSequence> RangedFireAnimation;

	//클립에 Fire 노티파이가 없을 때 사용할 발사 시점 비율
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Ranged", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float RangedFireFraction = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Ranged", meta = (ClampMin = "0.1"))
	float RangedPlayRate = 1.f;

	FTimerHandle RangedFireTimer;
	void StartRangedAttack(AYKBaseWeapon* Weapon);
	void PerformRangedAttack(TWeakObjectPtr<AYKRangedWeapon> ExpectedWeapon);
	virtual void BeginPlay() override;

	//[테스트 UI] 표시 여부와 속도 게이지 배치를 바꿔 보며 비교함. 제거 시 아래 속성들과 위의 enum 선언을 삭제
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (DisplayName = "Show Test UI"))
	bool bShowTestUI = true;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI"))
	bool bShowStaminaRing = true;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI"))
	bool bShowSpeedGauge = true;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI"))
	bool bShowCarryName = true;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI"))
	bool bShowPickupRing = true;

	//길게 누르기로 확정된 뒤 진행 링이 흐린 색에서 진해지는 데 걸리는 시간이며 단위는 초임
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI && bShowPickupRing", ClampMin = "0.0"))
	float TestPressRingBlendSeconds = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (EditCondition = "bShowTestUI && bShowSpeedGauge"))
	EYKTestSpeedGaugeStyle TestSpeedGaugeStyle = {};

	UFUNCTION()
	void HandleRangedAttackStatusChanged(EYKStatusEffect NewStatus);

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
