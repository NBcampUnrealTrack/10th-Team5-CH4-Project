#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/YKDataTables.h"
#include "YKPlayerCharacter.generated.h"

class AHUD;
class UAnimMontage;
class UAnimSequence;
class UCanvas;
class AYKBaseItem;
class AYKBaseWeapon;
class AYKMeleeWeapon;
class AYKMimicItem;
class AYKRangedWeapon;
enum class EYKTestSpeedGaugeStyle : uint8; //[테스트 UI] 제거 시 삭제
class UCameraComponent;
class USpringArmComponent;
class UYKCarryComponent;
class UYKMeleeHitBoxComponent;
class UYKOcclusionComponent;
class UYKSoundComponent;
class UYKStaminaComponent;
class UYKStatusEffectComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;
class UCameraShakeBase;
class USoundAttenuation;
class UAudioComponent;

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
//칼 모션 외에 근접 공격 후보로 추가할 모션임
USTRUCT(BlueprintType)
struct FYKMeleeAttackClip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Combat")
	TObjectPtr<UAnimSequence> Animation;

	//앞으로 내딛기 시작할 프레임임. 0보다 작으면 내딛지 않음
	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 LungeFrame = -1;

	//하체까지 움직이는 모션이면 켬. 켜면 전신 슬롯에서 재생해 걷는 다리 대신 모션의 다리 동작을 씀
	UPROPERTY(EditAnywhere, Category = "Combat")
	bool bFullBody = true;

	//이 모션만의 재생 속도임. 0이면 근접 공통 속도(MeleePlayRate)를 씀
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0"))
	float PlayRate = 0.0f;

	//켜면 거의 서 있을 때만 후보에 들어감. 제자리에서 크게 도는 모션용
	UPROPERTY(EditAnywhere, Category = "Combat")
	bool bStandingOnly = false;

	//전신 모션에서 이동과 다음 공격을 허용하고 섞어 빠지기 시작할 프레임임. 0보다 작으면 FullBodyAttackReleaseFraction을 씀
	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 ReleaseFrame = -1;

	//무기 명중 판정을 켜는 프레임임. 준비 동작이 긴 모션에서 들어 올리는 중에 맞지 않게 함. 0보다 작으면 모션 시작과 함께 켬
	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 HitStartFrame = -1;
};

//덫이 캐릭터에 거는 효과. 상태이상 시스템과 따로 플레이어 이동 쪽에서 처리함
UENUM(BlueprintType)
enum class EYKTrapEffect : uint8
{
	None,
	//곰덫: 제자리에 묶여 걷기·점프·대시를 못 함
	Rooted,
	//끈끈이 덫: 이동 속도가 줄어듦
	Slowed
};

UCLASS(meta = (PrioritizeCategories = "Test"))
class YOINK_API AYKPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	//서버 판정 결과를 조종하는 사람 화면 가운데 아래에 안내 문구로 띄움. 이동·운반 컴포넌트에서도 부름
	UFUNCTION(Client, Reliable)
	void ClientShowNotice(const FText& Text);

	//캐릭터의 카메라와 공용 스태미나 컴포넌트를 생성함
	AYKPlayerCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void SetSprintRequested(bool bRequested);

	//클라이언트에서 확인한 팀 번호로 이 캐릭터의 옷 색을 적용함
	UFUNCTION(BlueprintCallable, Category = "Team Appearance")
	void ApplyTeamAppearance(int32 TeamId);

	//누리 서버: PlayerState의 팀으로 옷 색 번호를 정해 복제함. 빙의할 때와 로비에서 팀이 바뀔 때 서버가 부름
	void RefreshTeamAppearance();

	//소유 플레이어의 공격 입력을 서버로 전달함
	void RequestAttack();

	//소유 플레이어의 대시 입력을 이동 예측에 기록함
	void RequestDash();

	//전신 공격 모션 중이라 이동을 느리게 해야 하면 참임. 이동 컴포넌트가 최고 속도에 배율을 곱함
	bool IsAttackMoveLocked() const;

	//원거리 무기가 이 방향으로 쏨. 카메라가 내려다보는 각도 대신 캐릭터 정면(수평)을 조준 방향으로 씀
	virtual FRotator GetBaseAimRotation() const override;

	//덫 액터가 밟혔을 때 서버에서 부름. 묶임이 감속보다 우선이고, 같은 효과는 더 늦게 끝나는 쪽을 씀. 기절과 겹쳐도 덫 시간은 그대로 흐름
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Trap")
	void ApplyTrapEffect(EYKTrapEffect Effect, float Duration, float SlowMultiplier = 0.5f);
	//지금 걸려 있는 덫 효과. 끝났으면 None
	EYKTrapEffect GetActiveTrapEffect() const;

	//서버 이동 처리가 매 이동마다 부름. 다른 플레이어 화면의 벽 미끄러짐 애니메이션용
	void SetReplicatedWallSliding(bool bSliding, int8 PosePercent)
	{
		bReplicatedWallSliding = bSliding;
		ReplicatedWallSlidePosePercent = PosePercent;
	}
	int8 GetReplicatedWallSlidePosePercent() const { return ReplicatedWallSlidePosePercent; }
	bool IsReplicatedWallSliding() const { return bReplicatedWallSliding; }
	//이동 속도에 곱하는 값. 묶임 0, 감속 SlowMultiplier, 없으면 1
	float GetTrapSpeedMultiplier() const;
	bool IsTrapRooted() const { return GetActiveTrapEffect() == EYKTrapEffect::Rooted; }
	float GetFullBodyAttackMoveSpeedMultiplier() const { return FullBodyAttackMoveSpeedMultiplier; }

	//발소리 노티파이가 부름. 물건을 들고 있으면 운반용 발소리를 냄. 각 화면에서 따로 재생함
	void PlayFootstep();

	//대시가 실제로 시작될 때 이동 컴포넌트가 부름. 서버는 다른 화면에, 소유 클라이언트는 자기 화면에 모션을 틂
	void HandleDashStarted();

	//서버 전용. 대시 중 매 틱 앞에 닿은 플레이어가 있으면 박치기를 검
	void CheckDashContact(const FVector& DashDirection);

	//서버 전용. 맞은 뒤 무적 시간 안이면 참임. 공격하는 쪽은 효과를 걸기 전에 이걸 확인함
	bool IsHitInvincible() const;

	//서버 전용. 공격 효과를 건 직후 부름. 무적 시간을 시작하고 모든 화면에 깜빡임을 보여 줌
	void StartHitInvincibility();

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	void DebugApplyStunGun();
#endif

	//DT_CharacterStats에서 읽어 적용한 수치임. 행을 못 찾으면 코드 기본값과 같은 값임
	const FYKCharacterStatsRow& GetCharacterStats() const { return CharacterStats; }

	//기존 BP 호출을 유지하기 위해 운반 컴포넌트의 값을 그대로 돌려줌
	UFUNCTION(BlueprintPure, Category = "Interaction")
	AYKBaseItem* GetCarriedItem() const;

	//상호작용 키를 길게 누르기 시작함. 주울 아이템이 있으면 줍고, 없으면 들고 있는 먹을 수 있는 아이템을 먹음
	UFUNCTION(Server, Reliable)
	void CTS_Interact();

	//상호작용 키를 누른 채 아이템 범위에 들어옴. 들어온 순간부터 줍기 시간을 새로 셈
	UFUNCTION(Server, Reliable)
	void CTS_InteractRetry();

	//상호작용 키를 짧게 눌렀다 뗌. 마지막에 든 아이템을 내려놓음
	UFUNCTION(Server, Reliable)
	void CTS_InteractTap();

	//길게 누르던 상호작용 키를 뗌. 진행 중인 줍기나 먹기를 취소함
	UFUNCTION(Server, Reliable)
	void CTS_InteractReleased();

	friend class UYKTrapSkillComponent;


	//명중한 플레이어가 확인된 뒤 서버에서 호출할 피격 반응
	bool ReceiveMeleeHit();

private:
	virtual void PossessedBy(AController* NewController) override;

	//줍기를 먼저 보고, bAllowUse면 주울 게 없을 때 먹기를 함. HeldSeconds만큼 이미 누른 것으로 보고 진행을 셈
	void TryInteract(float HeldSeconds, bool bAllowUse);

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
	//지금 E를 누르면 주울 아이템 하나만 테두리를 켬. 테스트 빌드에서는 범위 로그도 남김
	FTimerHandle InteractRangeTimer;
	TWeakObjectPtr<AYKBaseItem> LastRangeCandidate;
	void UpdateInteractCandidate();
	void ClearInteractCandidate();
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

	//설치할 미믹 BP임



	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> SwordAttackAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> SwordSlashAnimation;

	//칼 모션 2개와 함께 근접 공격 때 같은 확률로 고르는 추가 모션임
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TArray<FYKMeleeAttackClip> ExtraMeleeAttacks;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimSequence> LightHitAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<UAnimSequence> PunchHitAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<UMaterialInterface> PunchFlashMaterial;

	//맞은 순간부터 다시 맞지 않는 시간. 2026-11-18 2초로 줄임(캐릭터 수치는 준석 재량). 깜빡임도 이 시간 동안 이어짐. 단위는 초
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat", meta = (ClampMin = "0.01", Units = "s"))
	float HitInvincibleSeconds = 2.0f;

	//서버에서만 씀. 이 시각까지 무적임
	double HitInvincibleEndTime = -1.0;

	//깜빡임 한 번의 켜짐 또는 꺼짐 시간. 단위는 초
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.02"))
	float PunchFlashBlinkSeconds = 0.13f;

	//맞는 순간의 최대 밝기이며 1이면 완전한 흰색임
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PunchFlashMaxAmount = 1.0f;

	//무적이 끝날 때의 밝기 비율. 0이면 끝에서 완전히 사라지고, 1이면 끝까지 같은 밝기임
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PunchFlashEndAmountRatio = 0.1f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PunchFlashInstance;

	FTimerHandle PunchFlashTimer;
	double PunchFlashStartTime = 0.0;

	//무적이 끝날 때의 깜빡임 한 번 시간. 끝에 가까울수록 이 값까지 빨라져서 곧 끝난다는 걸 알려 줌. 단위는 초
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.02"))
	float PunchFlashEndBlinkSeconds = 0.13f;

	//깜빡임 진행도. 간격이 바뀌어도 끊기지 않게 지난 시간을 간격으로 나눠 누적함
	double PunchFlashBlinkPhase = 0.0;
	double PunchFlashLastUpdateTime = 0.0;

	UFUNCTION(NetMulticast, Reliable)
	void MC_PlayPunchFlash();

	//오버레이 머티리얼의 Amount를 1에서 0으로 줄이고 끝나면 오버레이를 해제함
	void UpdatePunchFlash();
	void FinishPunchFlash();

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Animation", meta = (ClampMin = "0.1"))
	float MeleePlayRate = 0.8f;

	double NextMeleeAttackTime = 0.0;

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayCombatAnimation(UAnimSequence* Animation, float PlayRate, float BlendOutSeconds = 0.08f, float BlendInSeconds = 0.05f, bool bFullBody = false, float ReleaseFraction = -1.0f);

	//주먹 판정 박스임. 공격하는 손 본에 붙이고 빈손 공격 중에만 서버에서 켬. 크기·위치는 BP에서 맞춤
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Punch", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYKMeleeHitBoxComponent> PunchHitCollision;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<UAnimSequence> PunchAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<UAnimSequence> LeftPunchAnimation;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.1"))
	float PunchPlayRate = 0.75f;

	//주먹을 다시 쓸 수 있을 때까지의 시간임. 목업 Q 공격처럼 길게 둬서 자주 못 쓰게 함
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0.0", Units = "s"))
	float PunchCooldownSeconds = 4.0f;

	//주먹 모션에서 판정이 켜지는 프레임 구간. 왼손·오른손 모션이 같이 씀
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0"))
	int32 PunchHitStartFrame = 14;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "0"))
	int32 PunchHitEndFrame = 29;

	FTimerHandle PunchHitWindowTimer;

	//판정 끝 예약용. 판정 시작 타이머가 실행되는 도중 같은 핸들로 다시 걸면 엔진이 실행 중인 람다를 지워 서버가 죽어서 따로 둠
	FTimerHandle PunchHitEndTimer;

	//주먹 판정 박스의 반 크기. 보이는 주먹보다 크게 잡아 리치를 보완함. 단위는 cm
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "1.0"))
	float PunchHitBoxExtent = 30.0f;

	//주먹 판정 박스의 위아래 반 높이. 월드 기준이라 위아래로 같이 늘어남. 단위는 cm
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch", meta = (ClampMin = "1.0"))
	float PunchHitBoxHalfHeight = 55.0f;

	//주먹과 근접무기가 같이 쓰는 앞으로 내딛는 속도. 0이면 내딛지 않음. 단위는 cm/s
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat", meta = (ClampMin = "0.0"))
	float AttackLungeSpeed = 2300.0f;

	//서버와 때리는 클라이언트가 같은 속도로 내디뎌서 위치 보정이 튀지 않게 함
	UFUNCTION(Client, Reliable)
	void STC_AttackLunge(float Speed);
	void ApplyAttackLunge(float Speed);

	//근접무기를 휘두를 때 내딛는 시점. 모션별 프레임이라 재생 속도가 바뀌어도 같은 동작 순간에 내디딤
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Melee", meta = (ClampMin = "0"))
	int32 SwordAttackLungeFrame = 17;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Melee", meta = (ClampMin = "0"))
	int32 SwordSlashLungeFrame = 5;

	FTimerHandle MeleeLungeTimer;
	FTimerHandle MeleeHitStartTimer;

	//전신 공격 중 이동 속도 배율임
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FullBodyAttackMoveSpeedMultiplier = 0.4f;

	//전신 공격은 이 비율까지 이동이 느리고, 이 비율부터 섞어 빠지면서 원래 속도와 다음 공격을 허용함
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FullBodyAttackReleaseFraction = 0.8f;

	double AttackMoveLockEndTime = 0.0;
	FTimerHandle FullBodyAttackReleaseTimer;
	TWeakObjectPtr<UAnimMontage> FullBodyAttackMontage;

	//서버에서 내딛고, 원격 클라이언트가 조종하는 캐릭터면 그 클라이언트도 같이 내딛게 함
	void StartAttackLunge(float Speed);

	//주먹에 맞은 플레이어에게 거는 상태이상임
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch")
	EYKStatusEffect PunchStatusEffect = EYKStatusEffect::Stunned;

	//같은 팀을 맞혔을 때도 마지막 아이템을 떨어뜨릴지임. 끄면 같은 팀은 상태이상만 걸림
	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Punch")
	bool bPunchDropsTeammateItem = true;

	double NextPunchTime = 0.0;

	//주먹을 다시 쓸 수 있게 되는 서버 시각. 클라이언트가 준비 연출 시점을 계산하려고 받음
	UPROPERTY(ReplicatedUsing = OnRep_PunchReadyServerTime)
	float PunchReadyServerTime = 0.0f;

	UFUNCTION()
	void OnRep_PunchReadyServerTime();

	//주먹 쿨타임이 끝나는 순간 양손에 재생하는 반짝임. 준비됐다는 표시
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<UNiagaraSystem> PunchReadyEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch", meta = (ClampMin = "0.01"))
	float PunchReadyEffectScale = 0.18f;

	//끄면 본인 화면에서만 보임. 상대에게 쿨타임 정보를 줄지는 기획 결정 전이라 설정으로 둠
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	bool bShowPunchReadyToOthers = false;

	FTimerHandle PunchReadyTimer;

	//쿨타임 끝 시각에 맞춰 연출을 예약하고, 그 순간 양손에 이펙트를 재생함
	void SchedulePunchReadyPop();
	void StartPunchReadyPop();

	//렌즈 플레어 이펙트의 크기·화면 회전 입력을 넣고 재생함
	static void SetLensFlareParams(UNiagaraComponent* Effect, float Scale, float RotationDegrees, float PlayRate = 1.0f);

	//주먹에 맞은 자리에서 이 중 하나를 골라 크기와 회전을 조금씩 다르게 재생함
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TArray<TObjectPtr<UNiagaraSystem>> PunchHitEffects;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch", meta = (ClampMin = "0.01"))
	float PunchHitEffectMinScale = 1.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch", meta = (ClampMin = "0.01"))
	float PunchHitEffectMaxScale = 1.5f;

	//피격 이펙트 재생 속도 배율. 클수록 모든 동작이 빨라지고 그만큼 빨리 끝남
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch", meta = (ClampMin = "0.05"))
	float PunchHitEffectPlayRate = 4.0f;

	//주먹에 맞은 자리에서 재생하는 효과음. 랜덤 선택, 크기, 거리 감쇠는 사운드 큐(SC_PunchHit) 안에서 처리함
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Punch")
	TObjectPtr<USoundBase> PunchHitSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Hit")
	TObjectPtr<USoundBase> CatHitSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Hit")
	TArray<TObjectPtr<USoundBase>> CatShockSounds;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Hit")
	TObjectPtr<USoundAttenuation> CatShockAttenuation;

	UPROPERTY(EditDefaultsOnly, Category = "Camera|Hit")
	TSubclassOf<UCameraShakeBase> HitCameraShake;

	UPROPERTY(EditDefaultsOnly, Category = "Camera|Hit", meta = (ClampMin = "0"))
	float HitCameraShakeScale = 1.0f;

	void PlayVictimCry(EYKStatusEffect Status);

	UFUNCTION(NetMulticast, Reliable)
	void MC_PlayVictimCry(USoundBase* Sound, FVector_NetQuantize Location, bool bShock);

	bool bApplyingDelayedDashStun = false;

	//평소 발소리임
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Footstep")
	TObjectPtr<USoundBase> FootstepSound;

	//무거운 물건을 들고 있을 때 발소리임
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Footstep")
	TObjectPtr<USoundBase> CarryFootstepSound;

	//발소리 볼륨 배율임
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Footstep", meta = (ClampMin = "0.0"))
	float FootstepVolume = 0.15f;

	//운반 감속으로 속도 배율이 이 값 이하가 되면 무거운 발소리로 바꿈. 0.7이면 든 무게 합 30 이상(무게 20짜리 2개부터)
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Footstep", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeavyFootstepSpeedMultiplier = 0.7f;

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayPunchHitEffect(FVector_NetQuantize Location, FRotator FacingRotation);

	//대시 모션임. 전신 슬롯에서 틂
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Dash")
	TObjectPtr<UAnimSequence> DashAnimation;

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayDashAnimation();
	void PlayDashAnimation();

	//박치기로 밀려난 뒤 기절을 거는 타이머임
	FTimerHandle DashStunTimer;

	//=========================================
	// hud 관련 함수 희중
	// 대시 공격을 가한 플레이어를 보관함
	TWeakObjectPtr<AYKPlayerCharacter> DashStunInstigator;
	//=========================================

	void ApplyDashStun();

	//이번 주먹에 이미 맞힌 대상임. 캡슐과 메시가 따로 겹쳐도 한 번만 맞힘
	TSet<TWeakObjectPtr<AActor>> PunchHitActors;

	//이번 주먹 모션임. 이 모션이 끝날 때만 판정을 끝냄
	TWeakObjectPtr<UAnimMontage> PunchMontage;

	//서버에서 빈손 공격을 시작함. 모션을 틀고 모션이 끝날 때까지 주먹 판정을 켬
	void StartPunch();

	//주먹 박스에 걸린 대상을 확인해 상태이상을 걸고 마지막 아이템을 떨어뜨림
	void OnPunchHit(AActor* OtherActor);

	UFUNCTION()
	void OnPunchMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	//주먹 판정을 끄고 맞힌 대상 목록과 모션 알림 연결을 비움
	void EndPunch();

	//누리 서버: 판정 시작/끝 타이머 콜백. 람다 대신 멤버 함수라 실행 중에 타이머가 지워져도 캡처가 사라지지 않음
	void BeginPunchHitWindow();
	void EndPunchHitWindow();

	//이번 주먹의 판정 유지 시간. StartPunch에서 계산해 BeginPunchHitWindow가 씀
	float PunchHitWindowSeconds = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Ranged")
	TObjectPtr<UAnimSequence> RangedFireAnimation;

	//클립에 Fire 노티파이가 없을 때 사용할 발사 시점 비율
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Ranged", meta = (ClampMin = "0.01", ClampMax = "0.99"))
	float RangedFireFraction = 0.4f;

	UPROPERTY(VisibleAnywhere, Category = "DataTable|Combat|Ranged", meta = (ClampMin = "0.1"))
	float RangedPlayRate = 1.f;

	FTimerHandle RangedFireTimer;
	void StartRangedAttack(AYKBaseWeapon* Weapon);
	void PerformRangedAttack(TWeakObjectPtr<AYKRangedWeapon> ExpectedWeapon);

	//쏘는 모션이 끝나면 무기를 평소 소켓으로 되돌리는 타이머임
	FTimerHandle RangedFireSocketTimer;
	//원거리 무기를 발사 소켓 또는 평소 소켓으로 다시 붙임. 서버에서 부름
	void SetRangedFireSocket(TWeakObjectPtr<AYKRangedWeapon> Weapon, bool bFiring);
	virtual void BeginPlay() override;
	virtual void PostInitializeComponents() override;
	//덫에 묶여 있으면 점프하지 않음
	virtual bool CanJumpInternal_Implementation() const override;

	//캐릭터 수치를 읽을 DT 행임. 수치는 DT_CharacterStats에서 고침
	UPROPERTY(EditDefaultsOnly, Category = "DataTable")
	FDataTableRowHandle CharacterStatsRow;

	//PIE에서 실제로 적용된 값을 보기 위한 복사본임
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "DataTable")
	FYKCharacterStatsRow CharacterStats;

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

	//상태이상별 겉모습 연출. 모든 화면에서 상태 변화 알림을 받아 켜고 끔
	UFUNCTION()
	void HandleStatusVisualChanged(EYKStatusEffect NewStatus);

	UPROPERTY(VisibleAnywhere, Category = "Status Audio")
	TObjectPtr<UAudioComponent> StunAudio;

	UPROPERTY(VisibleAnywhere, Category = "Status Audio")
	TObjectPtr<UAudioComponent> DanceAudio;

	UPROPERTY(EditDefaultsOnly, Category = "Status Audio")
	TSoftObjectPtr<USoundBase> DanceMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/AYoink/Audio/SW_Cat_DanceMusic.SW_Cat_DanceMusic")));

	UPROPERTY(VisibleAnywhere, Category = "Combat|Status")
	TObjectPtr<UNiagaraComponent> StunElectricity;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StunOverlay;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> StunOverlayMaterial;


	UPROPERTY(Replicated)
	double StunEndsAt = 0.0;

	//서버가 계산한 벽 미끄러짐 여부. 조종하는 본인은 자기 이동 결과를 쓰므로 나머지 화면에만 보냄
	UPROPERTY(Replicated)
	bool bReplicatedWallSliding = false;

	UPROPERTY(Replicated)
	int8 ReplicatedWallSlidePosePercent = 0;

	//덫 효과는 서버 시각 기준 끝 시각으로 복제해, 소유 클라이언트의 이동 예측도 같은 속도를 씀
	UPROPERTY(Replicated)
	EYKTrapEffect TrapEffect = EYKTrapEffect::None;
	UPROPERTY(Replicated)
	double TrapEffectEndsAt = 0.0;
	UPROPERTY(Replicated)
	float TrapSlowMultiplier = 1.f;
	double GetServerTimeSeconds() const;
	float StunOverlayPeak = 0.f;
	float StunOverlayAmount = 0.f;

	FTimerHandle StunContactTimer;
	FTimerHandle StunFadeTimer;
	TSet<TWeakObjectPtr<AYKPlayerCharacter>> StunContacts;
	double StunFadeStartedAt = 0.0;
	void SpreadStunOnContact();
	void UpdateStunFade();

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> StunShakeMesh;

	FTimerHandle StunShakeTimer;
	double StunShakeStartedAt = 0.0;
	void UpdateStunShake();
	void StopStunShake();

	UPROPERTY(ReplicatedUsing = OnRep_StunGunEffectActive)
	bool bStunGunEffectActive = false;

	UFUNCTION()
	void OnRep_StunGunEffectActive();

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status")
	TSoftObjectPtr<USoundBase> FrozenSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/AYoink/Audio/SW_FrozenIce.SW_FrozenIce")));

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayFrozenSound(float StartSeconds);

	void StartFrozenVisual();
	void StopFrozenVisual();

	//얼음에 갇혔을 때 캐릭터를 감싸는 얼음 덩어리 메시와 머티리얼
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status")
	TObjectPtr<UStaticMesh> FrozenIceMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status")
	TObjectPtr<UMaterialInterface> FrozenIceMaterial;

	//얼음 크기 배율. 높이는 캐릭터 키, 폭은 캐릭터 너비에 맞춘 뒤 이 범위 안의 값을 곱해 맞을 때마다 조금씩 달라짐
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status", meta = (ClampMin = "0.1"))
	float FrozenIceMinSizeRatio = 1.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status", meta = (ClampMin = "0.1"))
	float FrozenIceMaxSizeRatio = 1.55f;

	//얼음 폭. 캐릭터 너비(캡슐 지름)에 대한 비율이며 위 크기 배율이 한 번 더 곱해짐
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status", meta = (ClampMin = "0.1"))
	float FrozenIceWidthRatio = 1.5f;

	//얼음이 기울어지는 최대 각도. 좌우로는 아무 방향이나 돌림
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status", meta = (ClampMin = "0.0", ClampMax = "45.0"))
	float FrozenIceMaxTiltDegrees = 10.0f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FrozenIceComponent;

	//춤 상태일 때 반복 재생할 춤. 서버가 하나를 골라 모든 화면에 같은 춤을 보여 줌
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status")
	TArray<TObjectPtr<UAnimSequence>> DanceAnimations;

	//기절했을 때 한 번 트는 피격 모션임. 전신 슬롯에서 틂
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Status")
	TObjectPtr<UAnimSequence> HitReactAnimation;

	//주먹에 맞았을 때 Heavy 피격 모션을 전신 슬롯에서 틂. 기절 피격 모션(Light)보다 우선함
	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayPunchHitReact();

	//재생 중인 주먹 피격 모션. 기절 처리에서 Light로 덮지 않게 확인함
	TWeakObjectPtr<UAnimMontage> PunchHitReactMontage;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayDance(int32 DanceIndex, float MusicStartFraction);

	void StopDanceVisual();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> DanceMontage;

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
