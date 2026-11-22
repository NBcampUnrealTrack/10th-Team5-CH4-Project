#include "Characters/YKPlayerCharacter.h"
#include "Characters/YKPlayerController.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/YKPlayerState.h"
#include "Core/YKPunchingStand.h"
#include "Net/UnrealNetwork.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKTrapSkillComponent.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "Item/YKMeleeWeapon.h"
#include "Item/YKRangedWeapon.h"
#include "Item/Steal/YKMimicItem.h"
#include "TimerManager.h"
#include "Templates/UnrealTemplate.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DataTable.h"
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Components/YKMeleeHitBoxComponent.h"
#include "Components/YKOcclusionComponent.h"
#include "Components/YKSoundComponent.h"
#include "Components/YKStaminaComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/YKStatusEffectComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/GameStateBase.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"
#include "Components/YKTestStatusComponent.h" //[테스트 UI] 제거 시 삭제
//희중
#include "Core/Steal/YKStealGameState.h"

namespace
{
	constexpr float StunFadeSeconds = 0.3f;
	constexpr float StunOverlayLeadIn = 0.2f;
	constexpr float StunOverlayRiseSeconds = 0.2f;
	constexpr float StunOverlayRecoverySeconds = 1.f;
	//캐릭터 주변을 넓게 볼 수 있도록 카메라 거리를 750cm로 설정함
	constexpr float DefaultCameraArmLength = 750.0f;

	//공격 모션의 마지막 10%부터 다음 공격으로 이어갈 수 있음
	constexpr float MeleeChainStartFraction = 0.9f;
}

AYKPlayerCharacter::AYKPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UYKCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	TestSpeedGaugeStyle = EYKTestSpeedGaugeStyle::FootArc; //[테스트 UI] 제거 시 삭제

	//BP에서 팀별로 바꿀 수 있는 유니폼의 초기 색상
	Team0Palette.OutfitColor = FLinearColor::FromSRGBColor(FColor(190, 45, 66));
	Team0Palette.ScarfColor = Team0Palette.BeltColor;
	Team1Palette.OutfitColor = FLinearColor::FromSRGBColor(FColor(45, 67, 246));
	Team1Palette.BeltColor = FLinearColor::FromSRGBColor(FColor(134, 132, 131));
	Team1Palette.ScarfColor = Team1Palette.BeltColor;
	Team2Palette.OutfitColor = FLinearColor::FromSRGBColor(FColor(46, 176, 103));
	Team2Palette.ScarfColor = FLinearColor::FromSRGBColor(FColor(255, 236, 179));

	//캐릭터 생성 시 공용 스태미나도 함께 생성함
	StaminaComponent = CreateDefaultSubobject<UYKStaminaComponent>(TEXT("StaminaComponent"));

	//맞았을 때 쓰러짐과 회복을 처리함
	StatusEffectComponent = CreateDefaultSubobject<UYKStatusEffectComponent>(TEXT("StatusEffectComponent"));

	//아이템 들기·내려놓기와 쓰러질 때 떨어뜨리기를 처리함
	CreateDefaultSubobject<UYKTrapSkillComponent>(TEXT("TrapSkills"));
	CarryComponent = CreateDefaultSubobject<UYKCarryComponent>(TEXT("CarryComponent"));

	SoundComponent = CreateDefaultSubobject<UYKSoundComponent>(TEXT("SoundComponent"));

	OcclusionComponent = CreateDefaultSubobject<UYKOcclusionComponent>(TEXT("OcclusionComponent"));

	//몸체가 시점 회전을 따라가지 않고 이동 입력 방향을 향하도록 설정함
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	//기본 외형과 AnimBP를 연결함. 파생 BP에 저장된 외형 설정은 BP에서 별도로 확인함
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> CatMesh(
		TEXT("/Game/AYoink/Characters/Meshs/Cat/cat_base_white_cm.cat_base_white_cm"));
	if (CatMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(CatMesh.Object);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Character] Default cat mesh could not be loaded."));
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> CatAnimClass(
		TEXT("/Game/AYoink/Characters/Animations/ABP_Cat"));
	if (CatAnimClass.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(CatAnimClass.Class);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Character] ABP_Cat could not be loaded."));
	}

	//ACharacter 기본값은 화면에 그릴 때만 뼈를 갱신해서 화면 없는 데디 서버에서는 손 소켓이 멈춰 있음. 무기 콜리전이 손을 따라가게 항상 갱신함
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_SwordAttack.Anim_Vexa_SwordAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SlashClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_SwordSlash.Anim_Vexa_SwordSlash"));
	SwordAttackAnimation = AttackClip.Object;
	SwordSlashAnimation = SlashClip.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HighSpinClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Standing_Melee_Attack_360_High.Anim_Standing_Melee_Attack_360_High"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HorizontalClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Standing_Melee_Attack_Horizontal.Anim_Standing_Melee_Attack_Horizontal"));
	//내딛기 프레임은 무기를 휘두르는 공격 타이밍임
	//360 회전 모션은 전신으로 나오고, 서 있든 걷든 다른 모션과 같은 확률로 나옴
	//가로 베기는 칼처럼 상체로 틀어서 하체는 걷기를 유지하고 공격 중에도 그대로 움직임
	//360 회전은 79프레임부터 섞여 빠지면서 다시 움직일 수 있음
	//명중 판정 시작은 모션별로 지정함.
	ExtraMeleeAttacks = { FYKMeleeAttackClip{ HighSpinClip.Object, 62, true, 1.2f, false, 79, 63.0f }, FYKMeleeAttackClip{ HorizontalClip.Object, 57, false, 1.2f, false, -1, 58.0f } };
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_RecivingLightDamage.Anim_Vexa_RecivingLightDamage"));
	LightHitAnimation = HitClip.Object;
	if (!HitClip.Succeeded())
	{
		UE_LOG(LogTemp, Error, TEXT("[Attack] Default light hit animation could not be loaded."));
	}
	if (!AttackClip.Succeeded() || !SlashClip.Succeeded())
	{
		UE_LOG(LogTemp, Error, TEXT("[Attack] Missing default sword clip: Attack=%s Slash=%s"),
			*GetNameSafe(SwordAttackAnimation), *GetNameSafe(SwordSlashAnimation));
	}

	//주먹 판정은 경찰 주먹과 같은 박스를 씀. 콜리전 설정은 컴포넌트가 맡음
	PunchHitCollision = CreateDefaultSubobject<UYKMeleeHitBoxComponent>(TEXT("PunchHitCollision"));
	PunchHitCollision->SetupAttachment(GetMesh(), TEXT("hand_r"));
	PunchHitCollision->SetBoxExtent(FVector(15.0f, 15.0f, 15.0f));

	static ConstructorHelpers::FObjectFinder<UAnimSequence> PunchHitClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_RecivingHeavyDamage.Anim_Vexa_RecivingHeavyDamage"));
	PunchHitAnimation = PunchHitClip.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlashMaterial(
		TEXT("/Game/AYoink/Characters/Materials/M_PunchFlash.M_PunchFlash"));
	PunchFlashMaterial = FlashMaterial.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StunMaterial(
		TEXT("/Game/AYoink/Characters/Materials/M_Cat_StunOverlay.M_Cat_StunOverlay"));
	StunOverlayMaterial = StunMaterial.Object;
	static ConstructorHelpers::FObjectFinder<UDataTable> StatsTable(
		TEXT("/Game/AYoink/Core/Data/DT_CharacterStats.DT_CharacterStats"));
	CharacterStatsRow.DataTable = StatsTable.Object;
	CharacterStatsRow.RowName = TEXT("TuxedoCat");
	static ConstructorHelpers::FObjectFinder<USoundBase> StepSound(
		TEXT("/Game/AYoink/Audio/SC_CatFootstep_Default.SC_CatFootstep_Default"));
	FootstepSound = StepSound.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> CarryStepSound(
		TEXT("/Game/AYoink/Audio/SC_CatFootstep_Carry.SC_CatFootstep_Carry"));
	CarryFootstepSound = CarryStepSound.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DashClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_Dash.Anim_Vexa_Dash"));
	DashAnimation = DashClip.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitReactClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_RecivingLightDamage.Anim_Vexa_RecivingLightDamage"));
	HitReactAnimation = HitReactClip.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ReadyEffect(
		TEXT("/Game/Marketplace/Vefects/Rainbow_Lens_Flare_VFX/VFX/Particles/VFX_Rainbow_Lens_Flare_Combo_01.VFX_Rainbow_Lens_Flare_Combo_01"));
	PunchReadyEffect = ReadyEffect.Object;
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> HitEffectA(
		TEXT("/Game/Marketplace/Vefects/Rainbow_Lens_Flare_VFX/VFX/Particles/NS_Rainbow_Lens_Flare_09.NS_Rainbow_Lens_Flare_09"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> HitEffectB(
		TEXT("/Game/Marketplace/Vefects/Rainbow_Lens_Flare_VFX/VFX/Particles/NS_Rainbow_Lens_Flare_06.NS_Rainbow_Lens_Flare_06"));
	PunchHitEffects = { HitEffectA.Object, HitEffectB.Object };
	static ConstructorHelpers::FObjectFinder<USoundBase> HitSound(TEXT("/Game/AYoink/Audio/SC_PunchHit.SC_PunchHit"));
	PunchHitSound = HitSound.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> CatHit(TEXT("/Game/AYoink/Audio/Cat/SC_CatHit_Random.SC_CatHit_Random"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Shock03(TEXT("/Game/AYoink/Audio/Cat/Animal_Cat_Miaw_03_Wav.Animal_Cat_Miaw_03_Wav"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Shock04(TEXT("/Game/AYoink/Audio/Cat/Animal_Cat_Miaw_04_Wav.Animal_Cat_Miaw_04_Wav"));
	static ConstructorHelpers::FObjectFinder<USoundAttenuation> CombatAttenuation(TEXT("/Game/AYoink/Audio/ATT_YKPlayerCombat.ATT_YKPlayerCombat"));
	CatHitSound = CatHit.Object;
	CatShockSounds = { Shock03.Object, Shock04.Object };
	CatShockAttenuation = CombatAttenuation.Object;
	//피격 셰이크 에셋이 준비된 경우에만 기본 클래스를 불러옴
	if (FPackageName::DoesPackageExist(TEXT("/Game/AYoink/Characters/Camera/CS_YKSelfHit")))
	{
		static ConstructorHelpers::FClassFinder<UCameraShakeBase> HitShake(TEXT("/Game/AYoink/Characters/Camera/CS_YKSelfHit"));
		if (HitShake.Succeeded())
		{
			HitCameraShake = HitShake.Class;
		}
	}
	//캡슐 중심에서 재생해 감전 중 몸 메시의 표시 전환과 관계없이 유지함
	StunElectricity = CreateDefaultSubobject<UNiagaraComponent>(TEXT("StunElectricity"));
	StunElectricity->SetupAttachment(GetCapsuleComponent());
	StunElectricity->SetAutoActivate(false);
	StunAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("StunAudio"));
	DanceAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("DanceAudio"));
	DanceAudio->VolumeMultiplier = 0.175f;
	for (UAudioComponent* Audio : { StunAudio.Get(), DanceAudio.Get() })
	{
		Audio->SetupAttachment(GetCapsuleComponent());
		Audio->SetAutoActivate(false);
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> StunLoop(
		TEXT("/Game/AYoink/Audio/SW_Cat_StunLoop.SW_Cat_StunLoop"));
	StunAudio->SetSound(StunLoop.Object);
	StunElectricity->SetRelativeScale3D(FVector(0.65f));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ElectricityAsset(
		TEXT("/Game/AYoink/Maps/SoStylized/Effects/Systems/NS_Cat_StunElectricity.NS_Cat_StunElectricity"));
	if (ElectricityAsset.Succeeded())
	{
		StunElectricity->SetAsset(ElectricityAsset.Object);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load NS_Cat_StunElectricity"));
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> IceMesh(TEXT("/Game/Marketplace/LPRiverForest/Meshes/Rocks/SM_LPRock01.SM_LPRock01"));
	FrozenIceMesh = IceMesh.Object;
	//빙결 시 바위 메시에 반투명 얼음 머티리얼을 적용함
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceMaterial(TEXT("/Game/AYoink/Characters/Materials/M_FrozenIceChunk.M_FrozenIceChunk"));
	FrozenIceMaterial = IceMaterial.Object;
	//춤 상태에서 랜덤으로 고를 춤 애니메이션
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceA(TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Chicken_Dance.Anim_Chicken_Dance"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceB(TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Silly_Dancing.Anim_Silly_Dancing"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DanceC(TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Ymca_Dance.Anim_Ymca_Dance"));
	for (UAnimSequence* Dance : { DanceA.Object, DanceB.Object, DanceC.Object })
	{
		if (Dance)
		{
			DanceAnimations.Add(Dance);
		}
	}
	if (!PunchHitClip.Succeeded())
	{
		UE_LOG(LogTemp, Error, TEXT("[Punch] Default hit reaction animation could not be loaded."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> PunchClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Mutant_Punch_Right.Anim_Mutant_Punch_Right"));
	PunchAnimation = PunchClip.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> LeftPunchClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Mixamo/Anim_Mutant_Punch_Left.Anim_Mutant_Punch_Left"));
	LeftPunchAnimation = LeftPunchClip.Object;
	if (!LeftPunchClip.Succeeded())
	{
		UE_LOG(LogTemp, Error, TEXT("[Punch] Default left punch animation could not be loaded."));
	}
	if (!PunchClip.Succeeded())
	{
		UE_LOG(LogTemp, Error, TEXT("[Punch] Default punch animation could not be loaded."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> FireClip(
		TEXT("/Game/AYoink/Characters/Animations/TuxedoCat/Vexa_Manual/Anim_Vexa_GunShotComplete.Anim_Vexa_GunShotComplete"));
	RangedFireAnimation = FireClip.Object;

	//캐릭터의 루트를 기준으로 스프링암이 따라가도록 연결함
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(GetRootComponent());
	SpringArm->TargetArmLength = DefaultCameraArmLength;

	//캐릭터 몸체 회전 대신 컨트롤러의 시점 회전을 사용함
	SpringArm->bUsePawnControlRotation = true;

	//벽에 막혀도 카메라를 당기지 않음. 가림 물체의 표시 처리는 별도로 구현함
	SpringArm->bDoCollisionTest = false;

	//스프링암의 끝 소켓에 카메라를 붙여 암의 거리 계산 결과를 사용함
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void AYKPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	RefreshTeamAppearance();
}

void AYKPlayerCharacter::RefreshTeamAppearance()
{
	if (const AYKPlayerState* State = GetPlayerState<AYKPlayerState>())
	{
		//팀 번호가 enum으로 바뀌어서 Team0=0, Team1=1로 바꿔 넣음. None을 그대로 바꾸면 2라 Team2Palette가 칠해져서 INDEX_NONE으로 둠
		const EYKTeam Team = State->GetTeamId();
		AppearanceTeamId = Team == EYKTeam::None ? INDEX_NONE : static_cast<int32>(Team);
		ApplyTeamAppearance(AppearanceTeamId);
	}
}

void AYKPlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKPlayerCharacter, AppearanceTeamId);
	DOREPLIFETIME(AYKPlayerCharacter, PunchReadyServerTime);
	DOREPLIFETIME(AYKPlayerCharacter, bStunGunEffectActive);
	DOREPLIFETIME(AYKPlayerCharacter, StunEndsAt);
	DOREPLIFETIME_CONDITION(AYKPlayerCharacter, bReplicatedWallSliding, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AYKPlayerCharacter, ReplicatedWallSlidePosePercent, COND_SkipOwner);
	DOREPLIFETIME(AYKPlayerCharacter, TrapEffect);
	DOREPLIFETIME(AYKPlayerCharacter, TrapEffectEndsAt);
	DOREPLIFETIME(AYKPlayerCharacter, TrapSlowMultiplier);
}

void AYKPlayerCharacter::OnRep_PunchReadyServerTime()
{
	SchedulePunchReadyPop();
}

void AYKPlayerCharacter::SchedulePunchReadyPop()
{
	//데디 서버는 화면이 없고, 끈 상태면 본인 화면에서만 보여 줌
	if (GetNetMode() == NM_DedicatedServer || (!IsLocallyControlled() && !bShowPunchReadyToOthers))
	{
		return;
	}
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	const float Delay = static_cast<float>(PunchReadyServerTime - ServerNow);
	if (Delay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(PunchReadyTimer, this, &AYKPlayerCharacter::StartPunchReadyPop, Delay, false);
	}
}

void AYKPlayerCharacter::StartPunchReadyPop()
{
	//양손에 붙여 재생해서 움직여도 손을 따라감
	if (!PunchReadyEffect || !GetMesh())
	{
		return;
	}
	for (const FName HandBone : { FName(TEXT("hand_l")), FName(TEXT("hand_r")) })
	{
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(PunchReadyEffect, GetMesh(), HandBone, FVector::ZeroVector,
			FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true, false, ENCPoolMethod::None);
		SetLensFlareParams(Effect, PunchReadyEffectScale, 0.0f);
	}
}

void AYKPlayerCharacter::SetLensFlareParams(UNiagaraComponent* Effect, float Scale, float RotationDegrees, float PlayRate)
{
	if (!Effect)
	{
		return;
	}
	//렌즈 플레어 이펙트는 컴포넌트 크기를 쓰지 않고 User.Scale·User.RotationOffset 입력으로 크기와 화면상 회전을 정함
	//크기 입력이 실수인지 벡터인지 에셋마다 다를 수 있어 둘 다 넣음. 맞지 않는 쪽은 무시됨
	Effect->SetVariableFloat(TEXT("Scale"), Scale);
	Effect->SetVariableVec3(TEXT("Scale"), FVector(Scale));
	Effect->SetVariableFloat(TEXT("RotationOffset"), RotationDegrees);
	//입자 수명은 그대로 두고 이펙트 전체 시간을 빠르게 흐르게 함
	Effect->SetCustomTimeDilation(PlayRate);
	Effect->Activate(true);
}

void AYKPlayerCharacter::MC_PlayPunchHitEffect_Implementation(FVector_NetQuantize Location, FRotator FacingRotation)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	//효과음은 맞은 자리에서 재생함. 어떤 소리를 고를지, 크기, 거리 감쇠는 사운드 큐가 정함
	if (PunchHitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PunchHitSound, Location);
	}
	if (PunchHitEffects.IsEmpty())
	{
		return;
	}
	UNiagaraSystem* Effect = PunchHitEffects[FMath::RandRange(0, PunchHitEffects.Num() - 1)];
	if (!Effect)
	{
		return;
	}
	//화면을 향하는 그림이라 이펙트 입력으로 화면상 각도를 아무렇게나 돌려서 매번 조금씩 다르게 보이게 함
	const float Scale = FMath::FRandRange(FMath::Min(PunchHitEffectMinScale, PunchHitEffectMaxScale), FMath::Max(PunchHitEffectMinScale, PunchHitEffectMaxScale));
	UNiagaraComponent* Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, Location, FacingRotation, FVector::OneVector,
		true, false, ENCPoolMethod::None);
	SetLensFlareParams(Spawned, Scale, FMath::FRandRange(0.0f, 360.0f), PunchHitEffectPlayRate);
}

void AYKPlayerCharacter::OnRep_AppearanceTeamId()
{
	ApplyTeamAppearance(AppearanceTeamId);
}

void AYKPlayerCharacter::ApplyTeamAppearance(int32 TeamId)
{
	const FYKTeamPalette* const Palettes[] = { &Team0Palette, &Team1Palette, &Team2Palette };
	if (GetNetMode() == NM_DedicatedServer || TeamId < 0 || TeamId >= UE_ARRAY_COUNT(Palettes))
	{
		return;
	}

	//턱시도 메시의 첫 슬롯에 팀 팔레트를 적용함
	if (UMaterialInstanceDynamic* Material = GetMesh()->CreateDynamicMaterialInstance(0))
	{
		const FYKTeamPalette& Palette = *Palettes[TeamId];
		Material->SetVectorParameterValue(TEXT("TeamColor"), Palette.OutfitColor);
		Material->SetVectorParameterValue(TEXT("BeltColor"), Palette.BeltColor);
		Material->SetVectorParameterValue(TEXT("ScarfColor"), Palette.ScarfColor);
	}
}

void AYKPlayerCharacter::SetSprintRequested(bool bRequested)
{
	if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->SetSprintRequested(bRequested);
	}
}

AYKBaseItem* AYKPlayerCharacter::GetCarriedItem() const
{
	return CarryComponent ? CarryComponent->GetCarriedItem() : nullptr;
}

void AYKPlayerCharacter::UnPossessed()
{
	//조작자가 사라질 때 누르고 있던 달리기·점프 요청을 남기지 않음
	SetSprintRequested(false);
	StopJumping();
	if (HasAuthority())
	{
		GetWorldTimerManager().ClearTimer(RangedFireTimer);
		CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Cleanup);
	}
	Super::UnPossessed();
}

void AYKPlayerCharacter::CTS_Interact_Implementation()
{
	if (!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return;
	}

	//키를 누른 순간부터 진행을 세도록 짧게/길게 판정에 쓴 시간을 넘김
	const AYKPlayerController* PlayerController = Cast<AYKPlayerController>(Controller);
	TryInteract(PlayerController ? PlayerController->GetInteractTapSeconds() : 0.0f, true);
}

void AYKPlayerCharacter::CTS_InteractRetry_Implementation()
{
	if (!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None || CarryComponent->GetPickupProgress() >= 0.0f)
	{
		return;
	}

	//범위에 막 들어온 아이템이라 처음부터 셈. 먹기는 키를 누른 순간에만 시작함
	TryInteract(0.0f, false);
}

void AYKPlayerCharacter::TryInteract(float HeldSeconds, bool bAllowUse)
{
	//주울 수 있는 아이템이 있으면 줍기를 먼저 함. 결과는 HandlePickupFinished에서 기록함
	AYKBaseItem* Candidate = CarryComponent->FindPickupCandidate();
	if (Candidate && CarryComponent->CanCarry(Candidate))
	{
		//자기 팀이 놓은 미믹은 들 수 없음
		const AYKMimicItem* Mimic = Cast<AYKMimicItem>(Candidate);
		if (Mimic && !Mimic->CanBeCarriedBy(this))
		{
			ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] %s cannot carry own team mimic."), *GetName()), false);
			ClientShowNotice(NSLOCTEXT("Interact", "OwnTeamMimic", "우리 팀 미믹은 들 수 없습니다"));
			return;
		}

		const FName CarrySocket = CarryComponent->GetCarrySocketName(Candidate);
		if (!CarryComponent->HasCarrySocket(CarrySocket))
		{
			const FString Message = FString::Printf(TEXT("[ItemInteract][Server] Missing %s on %s."), *CarrySocket.ToString(), *GetName());
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
			ClientShowInteractLog(Message, FColor::Red);
#endif
			return;
		}
		CarryComponent->BeginPickup(Candidate, HeldSeconds);
		return;
	}

	if (!bAllowUse)
	{
		return;
	}

	//줍기가 막힌 이유를 CanCarry의 검사 순서에 맞춰 안내함.
	if (const AYKBaseItem* Blocked = CarryComponent->FindPickupCandidate(true))
	{
		const AYKBaseItem* Held = CarryComponent->GetCarriedItem();
		if (CarryComponent->HasPendingDrops())
		{
			ClientShowNotice(NSLOCTEXT("Interact", "CarryDropPending", "놓을 자리가 없어요. 조금 이동해 주세요."));
		}
		else if (Blocked->IsA<AYKBaseWeapon>() || (Held && Held->IsA<AYKBaseWeapon>()))
		{
			ClientShowNotice(NSLOCTEXT("Interact", "WeaponCarryOnly", "무기는 다른 물건과 같이 들 수 없습니다"));
		}
		else if (CarryComponent->GetCarriedItems().Num() >= CarryComponent->GetMaxCarryCount())
		{
			ClientShowNotice(FText::Format(NSLOCTEXT("Interact", "CarryFull", "더 이상 들 수 없습니다 (최대 {0}개)"),
				FText::AsNumber(CarryComponent->GetMaxCarryCount())));
		}
	}

	//주울 게 없으면 들고 있는 먹을 수 있는 아이템 중 마지막에 든 것을 먹음
	if (AYKBaseItem* Usable = CarryComponent->FindUsableItem())
	{
		CarryComponent->BeginUse(Usable, HeldSeconds);
		return;
	}

	ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] Carrier=%s Hold Candidate=%s Result=Skipped"),
		*GetName(), *GetNameSafe(Candidate)), false);
}

void AYKPlayerCharacter::CTS_InteractTap_Implementation()
{
	if (!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None || !CarryComponent->IsCarrying())
	{
		return;
	}

	//일반 사용에서 제외된 배치 대기 아이템도 내려놓기 로그에는 실제 대상을 표시함.
	AYKBaseItem* Item = CarryComponent->GetCarriedItems().Last().Get();
	const FName CarrySocket = CarryComponent->GetCarrySocketName(Item);
	const bool bSuccess = CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Place);
	ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] Carrier=%s Drop=%s Socket=%s Result=%s"),
		*GetName(), *GetNameSafe(Item), *CarrySocket.ToString(), bSuccess ? TEXT("OK") : TEXT("Skipped")), bSuccess);
	if (!bSuccess)
	{
		//주변 물건이나 벽 때문에 놓을 자리를 못 찾으면 화면에 알려 줌
		ClientShowNotice(NSLOCTEXT("YKCarry", "NoDropSpace", "내려놓을 공간이 없습니다"));
	}
}

void AYKPlayerCharacter::CTS_InteractReleased_Implementation()
{
	CarryComponent->CancelPickup();
}

void AYKPlayerCharacter::HandlePickupFinished(AYKBaseItem* Item, bool bUse, bool bSuccess)
{
	if (bSuccess && !bUse)
	{
		//같은 총을 바로 다시 주워도 이전 발사 예약은 이어지지 않음
		GetWorldTimerManager().ClearTimer(RangedFireTimer);
	}
	ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] Carrier=%s %s=%s Socket=%s Count=%d Result=%s"),
		*GetName(), bUse ? TEXT("Use") : TEXT("Pickup"), *GetNameSafe(Item), *CarryComponent->GetCarrySocketName(Item).ToString(),
		CarryComponent->GetCarriedItems().Num(), bSuccess ? TEXT("OK") : TEXT("Skipped")), bSuccess);
}

void AYKPlayerCharacter::ReportInteractResult(const FString& Message, bool bSuccess)
{
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	ClientShowInteractLog(Message, bSuccess ? FColor::Green : FColor::Yellow);
#endif
}



void AYKPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (IsLocallyControlled())
	{
		GetWorldTimerManager().SetTimer(InteractRangeTimer, this, &AYKPlayerCharacter::UpdateInteractCandidate, 0.1f, true);
	}
}

void AYKPlayerCharacter::ClearInteractCandidate()
{
	if (AYKBaseItem* LastCandidate = LastRangeCandidate.Get())
	{
		LastCandidate->SetOutlineEnabled(false);
	}
	LastRangeCandidate.Reset();
}

void AYKPlayerCharacter::UpdateInteractCandidate()
{
	if (!IsLocallyControlled())
	{
		GetWorldTimerManager().ClearTimer(InteractRangeTimer);
		ClearInteractCandidate();
		return;
	}

	AYKBaseItem* Candidate = StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None
		? CarryComponent->FindPickupCandidate() : nullptr;
	if (!CarryComponent->CanCarry(Candidate))
	{
		Candidate = nullptr;
	}
	//아이템 Overlap 이벤트가 별도로 켠 표시도 정리함. 부착/상태 복제 순서와 무관하게 실제 후보 하나만 남김.
	for (TActorIterator<AYKBaseItem> It(GetWorld()); It; ++It)
	{
		if (IsValid(It->ItemMesh))
		{
			const bool bShow = *It == Candidate && It->CanBePickedUp() && !It->GetAttachParentActor();
			if (It->ItemMesh->bRenderCustomDepth != bShow)
			{
				It->SetOutlineEnabled(bShow);
			}
		}
	}
	if (Candidate == LastRangeCandidate.Get())
	{
		return;
	}
	//실제로 주울 아이템이 바뀔 때만 이전 테두리를 끄고 새 아이템에 켬
	ClearInteractCandidate();
	if (Candidate)
	{
		Candidate->SetOutlineEnabled(true);
	}
	LastRangeCandidate = Candidate;
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	if (Candidate)
	{
		const FString Message = FString::Printf(TEXT("[ItemInteract][Local] In range: %s"), *Candidate->GetName());
		UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
		AppendInteractLog(Message, FColor::Cyan);
	}
#endif
}

void AYKPlayerCharacter::ClientShowInteractLog_Implementation(const FString& Message, FColor Color)
{
	AppendInteractLog(Message, Color);
}

void AYKPlayerCharacter::ClientShowNotice_Implementation(const FText& Text)
{
	if (AYKPlayerController* PC = Cast<AYKPlayerController>(GetController()))
	{
		PC->ShowTrapNotice(Text);
	}
}

void AYKPlayerCharacter::AppendInteractLog(const FString& Message, FColor Color)
{
	//누리 서버: 화면 왼쪽 위 [ItemInteract] 디버그 글자를 모든 경로(서버 결과, 로컬 In range 등)에서 끔. 같은 내용은 UE_LOG로 로그 파일에 남음
	//다시 보려면 아래 #if 0을 #if 1로 바꾸면 됨 (return;으로 막으면 C4702 unreachable code 경고가 에러로 빌드가 깨짐)
#if 0
	constexpr int32 MaxLines = 8;
	if (InteractLogLines.Num() >= MaxLines)
	{
		InteractLogLines.RemoveAt(0);
	}
	InteractLogLines.Add(FInteractLogLine{Message, Color, GetWorld()->GetTimeSeconds()});
	if (!InteractLogDrawHandle.IsValid())
	{
		InteractLogDrawHandle = AHUD::OnHUDPostRender.AddUObject(this, &AYKPlayerCharacter::DrawInteractLog);
	}
#endif
}

void AYKPlayerCharacter::DrawInteractLog(AHUD* HUD, UCanvas* Canvas)
{
	if (!HUD || !Canvas || !IsLocallyControlled() || HUD->GetOwningPlayerController() != GetController())
	{
		return;
	}

	//10초가 지난 줄은 지우고, 마지막 1초 동안 흐려지게 함
	constexpr double LineLifeSeconds = 10.0;
	constexpr double LineFadeSeconds = 1.0;
	const double Now = GetWorld()->GetTimeSeconds();
	InteractLogLines.RemoveAll([Now](const FInteractLogLine& Line) { return Now - Line.AddedTime >= LineLifeSeconds; });

	float Y = 48.f;
	for (const FInteractLogLine& Line : InteractLogLines)
	{
		FLinearColor Color(Line.Color);
		Color.A = FMath::Clamp(static_cast<float>((LineLifeSeconds - (Now - Line.AddedTime)) / LineFadeSeconds), 0.f, 1.f);
		Canvas->K2_DrawText(GEngine->GetSmallFont(), Line.Message, FVector2D(16.f, Y),
			FVector2D::UnitVector, Color);
		Y += 20.f;
	}
}

void AYKPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StunAudio->Stop();
	DanceAudio->Stop();
	StopStunShake();
	GetWorldTimerManager().ClearTimer(StunFadeTimer);
	GetWorldTimerManager().ClearTimer(StunContactTimer);
	GetWorldTimerManager().ClearTimer(DashStunTimer);
	//들고 있던 아이템 정리는 운반 컴포넌트의 EndPlay에서 처리함
	GetWorldTimerManager().ClearTimer(InteractRangeTimer);
	ClearInteractCandidate();
	GetWorldTimerManager().ClearTimer(RangedFireTimer);
	GetWorldTimerManager().ClearTimer(MeleeLungeTimer);
	GetWorldTimerManager().ClearTimer(MeleeHitStartTimer);
	GetWorldTimerManager().ClearTimer(FullBodyAttackReleaseTimer);
	GetWorldTimerManager().ClearTimer(PunchReadyTimer);
	FinishPunchFlash();
	EndPunch();
	StatusEffectComponent->OnStatusChanged.RemoveDynamic(this, &AYKPlayerCharacter::HandleRangedAttackStatusChanged);
	AHUD::OnHUDPostRender.Remove(InteractLogDrawHandle);
	Super::EndPlay(EndPlayReason);
}

void AYKPlayerCharacter::RequestDash()
{
	//상태이상 중에는 이동이 꺼져 있어 이동 컴포넌트가 걸러 줌. 여기서는 입력만 기록함
	if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(GetCharacterMovement()))
	{
		//조작하는 화면에서 안 나가는 이유를 바로 알려 줌. 실제 판정은 이동 컴포넌트가 그대로 함
		AYKPlayerController* NoticePC = IsLocallyControlled() ? Cast<AYKPlayerController>(Controller) : nullptr;
		const UYKStaminaComponent* Stamina = FindComponentByClass<UYKStaminaComponent>();
		if (NoticePC && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None && !Movement->IsDashing())
		{
			if (IsTrapRooted())
			{
				NoticePC->ShowTrapNotice(NSLOCTEXT("Notice", "TrapRooted", "덫에 걸려 움직일 수 없습니다"));
			}
			else if (Stamina && Stamina->GetCurrentStamina() < Movement->GetDashStaminaCost())
			{
				NoticePC->ShowTrapNotice(NSLOCTEXT("Notice", "DashNoStamina", "스태미나가 부족합니다"));
			}
		}
		Movement->RequestDash();
	}
}

void AYKPlayerCharacter::PlayFootstep()
{
	//데디 서버는 소리를 낼 화면이 없음
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	//가벼운 물건 하나로는 바꾸지 않고, 눈에 띄게 느려질 만큼 무거울 때만 무거운 발소리를 냄
	const bool bHeavy = CarryComponent && CarryComponent->GetCarriedItems().Num() > 0
		&& CarryComponent->GetGroundSpeedMultiplier() <= HeavyFootstepSpeedMultiplier;
	USoundBase* Sound = bHeavy && CarryFootstepSound ? CarryFootstepSound.Get() : FootstepSound.Get();
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetMesh()->GetComponentLocation(), FootstepVolume);
	}
}

void AYKPlayerCharacter::HandleDashStarted()
{
	if (HasAuthority())
	{
		MC_PlayDashAnimation();
	}
	else if (IsLocallyControlled())
	{
		//예측으로 먼저 시작한 소유 클라이언트는 서버 신호를 기다리지 않고 바로 틂
		PlayDashAnimation();
	}
}

void AYKPlayerCharacter::MC_PlayDashAnimation_Implementation()
{
	//소유 클라이언트는 예측 때 이미 틀었음
	if (GetNetMode() == NM_DedicatedServer || (IsLocallyControlled() && !HasAuthority()))
	{
		return;
	}
	PlayDashAnimation();
}

void AYKPlayerCharacter::PlayDashAnimation()
{
	if (!DashAnimation)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(DashAnimation, TEXT("FullBody"), 0.05f, 0.15f, 1.0f);
	}
}

void AYKPlayerCharacter::CheckDashContact(const FVector& DashDirection)
{
	if (!HasAuthority())
	{
		return;
	}

	//캡슐끼리는 서로 막아서 닿기 직전에 멈추므로 조금 크게 검사함
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Capsule->GetComponentLocation(), Capsule->GetComponentQuat(),
		FCollisionObjectQueryParams(ECC_Pawn), Capsule->GetCollisionShape(10.f),
		FCollisionQueryParams(SCENE_QUERY_STAT(DashContact), false, this));
	for (const FOverlapResult& Hit : Hits)
	{
		AYKPlayerCharacter* Target = Cast<AYKPlayerCharacter>(Hit.GetActor());
		if (!Target || Target == this || Hit.GetComponent() != Target->GetCapsuleComponent())
		{
			continue;
		}
		//대시 방향 앞쪽에 있는 상대만 박치기로 봄
		const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(ToTarget, DashDirection) < 0.3f)
		{
			continue;
		}

		//부딪히면 무적이든 아니든 내 대시는 거기서 멈춤
		if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(GetCharacterMovement()))
		{
			Movement->StopDash();
		}
		if (Target->IsHitInvincible() || Target->StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
		{
			UE_LOG(LogTemp, Log, TEXT("[Dash] %s bumped %s but no effect (Invincible=%d Status=%d)"),
				*GetName(), *Target->GetName(), Target->IsHitInvincible(), static_cast<int32>(Target->StatusEffectComponent->GetCurrentStatus()));
			return;
		}
		UE_LOG(LogTemp, Log, TEXT("[Dash] %s hit %s"), *GetName(), *Target->GetName());

		//같은 팀도 맞음. 팀원 아이템을 떨어뜨릴지는 주먹과 같은 설정을 씀
		const AYKPlayerState* MyState = GetPlayerState<AYKPlayerState>();
		const AYKPlayerState* TargetState = Target->GetPlayerState<AYKPlayerState>();
		const bool bTeammate = MyState && TargetState && MyState->GetTeamId() != EYKTeam::None && MyState->GetTeamId() == TargetState->GetTeamId();
		if (!bTeammate || bPunchDropsTeammateItem)
		{
			Target->CarryComponent->ReleaseLastCarriedItem(EYKItemReleaseReason::Ragdoll);
		}

		//기절하면 이동이 꺼져 밀려나지 않으므로, 먼저 밀어내고 잠시 뒤 기절을 검
		Target->LaunchCharacter(DashDirection * CharacterStats.DashKnockbackSpeed + FVector::UpVector * CharacterStats.DashKnockbackUpSpeed, true, true);
		Target->StartHitInvincibility();
		Target->MC_PlayPunchHitEffect((GetActorLocation() + Target->GetActorLocation()) * 0.5f, (-DashDirection).Rotation());
		if (Target->PunchHitAnimation)
		{
			Target->MC_PlayCombatAnimation(Target->PunchHitAnimation, 0.75f);
		}
		//희중
		// 기절 타이머가 끝났을 때 공격자를 확인할 수 있도록 저장
		Target->DashStunInstigator = this;

		// 밀려난 뒤 일정 시간이 지나면 기절 처리(희중 수정)
		Target->GetWorldTimerManager().SetTimer(
			Target->DashStunTimer,
			Target,
			&AYKPlayerCharacter::ApplyDashStun,
			FMath::Max(0.01f, CharacterStats.DashStunDelay),
			false
		);
		return;
	}
}

void AYKPlayerCharacter::ApplyDashStun()
{
	if (HasAuthority() && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None)
	{
		//대시 충돌 시점에 이미 울었으므로 후속 기절에서는 중복 재생하지 않는다.
		{
			TGuardValue<bool> ApplyingStun(bApplyingDelayedDashStun, true);
			StatusEffectComponent->ApplyStatus(EYKStatusEffect::Stunned);
		}

		//=============================
		//희중 hud
		// 실제 기절 적용 조건을 통과한 경우에만 공격자 통계 증가
		if (AYKPlayerCharacter* Attacker = DashStunInstigator.Get())
		{
			if (AYKStealGameState* StealGameState =
				GetWorld()->GetGameState<AYKStealGameState>())
			{
				StealGameState->AddPlayerStatusEffect(
					Attacker->GetPlayerState<APlayerState>()
				);
			}
		}
		//=============================
	}

	
	//=============================
	//희중 hud
	DashStunInstigator.Reset();
	//=============================
}

void AYKPlayerCharacter::RequestAttack()
{
	if (IsLocallyControlled())
	{
		//무기가 아닌 물건을 들고 있으면 공격하지 않으므로 이유를 알려 줌
		const AYKBaseItem* Held = CarryComponent->GetCarriedItem();
		if (Held && !Held->IsA<AYKBaseWeapon>() && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None)
		{
			if (AYKPlayerController* NoticePC = Cast<AYKPlayerController>(Controller))
			{
				NoticePC->ShowTrapNotice(NSLOCTEXT("Notice", "CarryNoAttack", "물건을 든 동안은 공격할 수 없습니다"));
			}
		}
		CTS_Attack();
	}
}

void AYKPlayerCharacter::CTS_Attack_Implementation()
{
	//서버에서 현재 조작 중인 캐릭터의 요청인지 확인함
	if (!Controller)
	{
		return;
	}

	//상태이상 중에는 공격 요청을 받지 않음
	if (StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return;
	}

	//서버가 보관한 운반 아이템으로 공격하고 내구도 소모는 무기가 처리한다.
	AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(GetCarriedItem());
	if (!IsValid(Weapon) || Weapon->ItemState != EYKItemState::Carried)
	{
		//무기가 없으면 주먹으로 공격함. 무기가 아닌 물건을 들고 있으면 공격 키가 아무것도 하지 않음
		if (!CarryComponent->IsCarrying())
		{
			StartPunch();
		}
		return;
	}

	if (AYKMeleeWeapon* Melee = Cast<AYKMeleeWeapon>(Weapon))
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now < NextMeleeAttackTime || !Melee->CanAttack())
		{
			return;
		}

		//서버에서 한 번만 선택해 공격자와 관전자에게 같은 클립을 전달함
		//칼 모션 2개와 추가 모션을 같은 확률로 고름
		TArray<FYKMeleeAttackClip, TInlineAllocator<4>> Candidates;
		if (SwordAttackAnimation)
		{
			Candidates.Add({ SwordAttackAnimation, SwordAttackLungeFrame, false, 0.0f, false, -1, 18.5f });
		}
		if (SwordSlashAnimation)
		{
			Candidates.Add({ SwordSlashAnimation, SwordSlashLungeFrame, false, 0.0f, false, -1, 5.5f });
		}
		const bool bStanding = GetVelocity().SizeSquared2D() < FMath::Square(50.0f);
		for (const FYKMeleeAttackClip& Extra : ExtraMeleeAttacks)
		{
			if (Extra.Animation && (!Extra.bStandingOnly || bStanding))
			{
				Candidates.Add(Extra);
			}
		}
		if (Candidates.IsEmpty())
		{
			return;
		}
		const FYKMeleeAttackClip& Picked = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
		UAnimSequence* Clip = Picked.Animation;
		//동적 몽타주의 실제 길이에는 시퀀스 자체의 RateScale도 반영됨
		const float Rate = FMath::Max(0.1f, Picked.PlayRate > 0.0f ? Picked.PlayRate : MeleePlayRate);
		const float AssetRate = FMath::IsNearlyZero(Clip->RateScale) ? 1.f : FMath::Abs(Clip->RateScale);
		const float Duration = Clip->GetPlayLength() / (AssetRate * Rate);
		//전신 모션은 정한 프레임(없으면 공통 비율)부터 이동과 다음 공격을 허용함
		float ReleaseFraction = FullBodyAttackReleaseFraction;
		if (Picked.bFullBody && Picked.ReleaseFrame >= 0)
		{
			const double TotalFrames = Clip->GetPlayLength() * FMath::Max(1.0, Clip->GetSamplingFrameRate().AsDecimal());
			ReleaseFraction = TotalFrames > 0.0 ? FMath::Clamp(static_cast<float>(Picked.ReleaseFrame / TotalFrames), 0.0f, 1.0f) : ReleaseFraction;
		}
		const float ChainFraction = Picked.bFullBody ? ReleaseFraction : MeleeChainStartFraction;
		NextMeleeAttackTime = Now + FMath::Max(Duration * ChainFraction, Melee->GetAttackInterval());
		//이전 모션이 90% 지나 다음 공격이 들어오면 새 모션이 이어받음. 전신 모션은 자세 차이가 커서 더 길게 섞음
		MC_PlayCombatAnimation(Clip, Rate, Picked.bFullBody ? 0.2f : 0.08f, Picked.bFullBody ? 0.2f : 0.05f, Picked.bFullBody, ReleaseFraction);

		//한 번의 휘두르기에 한 번만 호출한다. 명중 판정과 내구도 소모는 무기가 처리함
		//판정은 켠 뒤 모션이 끝날 때까지 이어짐. 시작 프레임이 정해진 모션은 그때까지 미뤄서 들어 올리는 중에 맞지 않게 함
		const double HitClipFrameRate = FMath::Max(1.0, Clip->GetSamplingFrameRate().AsDecimal());
		const float HitDelay = Picked.HitStartFrame > 0.0f ? static_cast<float>(Picked.HitStartFrame / HitClipFrameRate / (AssetRate * Rate)) : 0.0f;
		if (HitDelay > 0.0f)
		{
			TWeakObjectPtr<AYKMeleeWeapon> WeakMelee = Melee;
			GetWorldTimerManager().SetTimer(MeleeHitStartTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakMelee]()
			{
				//그사이 무기를 놓았거나 상태이상에 걸렸으면 켜지 않음
				AYKMeleeWeapon* DelayedMelee = WeakMelee.Get();
				if (DelayedMelee && GetCarriedItem() == DelayedMelee && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None)
				{
					DelayedMelee->Attack();
				}
			}), HitDelay, false);
		}
		else
		{
			Melee->Attack();
		}

		//휘두를 때 앞으로 내디뎌 리치를 보완함
		const int32 LungeFrame = Picked.LungeFrame;
		const double ClipFrameRate = FMath::Max(1.0, Clip->GetSamplingFrameRate().AsDecimal());
		const float LungeDelay = static_cast<float>(LungeFrame / ClipFrameRate / (AssetRate * Rate));
		if (LungeFrame < 0)
		{
			//내딛기 프레임을 정하지 않은 모션은 제자리에서 휘두름
		}
		else if (LungeDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(MeleeLungeTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				StartAttackLunge(AttackLungeSpeed);
			}), LungeDelay, false);
		}
		else
		{
			StartAttackLunge(AttackLungeSpeed);
		}
	}
	else
	{
		StartRangedAttack(Weapon);
	}
}

void AYKPlayerCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	//서버·클라이언트가 같은 DT 값을 읽어야 이동 예측이 어긋나지 않음. 컴포넌트 BeginPlay보다 먼저 적용함
	if (const FYKCharacterStatsRow* Row = CharacterStatsRow.GetRow<FYKCharacterStatsRow>(TEXT("Character stats")))
	{
		CharacterStats = *Row;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CharacterStats] %s: DT row %s not found, using code defaults"),
			*GetName(), *CharacterStatsRow.RowName.ToString());
	}

	if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->ApplyCharacterStats(CharacterStats);
	}
	StaminaComponent->ApplyCharacterStats(CharacterStats);
	CarryComponent->ApplyCharacterStats(CharacterStats);

	HitInvincibleSeconds = CharacterStats.HitInvincibleSeconds;
	AttackLungeSpeed = CharacterStats.AttackLungeSpeed;
	MeleePlayRate = CharacterStats.MeleePlayRate;
	RangedPlayRate = CharacterStats.RangedPlayRate;
	SwordAttackLungeFrame = CharacterStats.SwordAttackLungeFrame;
	SwordSlashLungeFrame = CharacterStats.SwordSlashLungeFrame;
	PunchPlayRate = CharacterStats.PunchPlayRate;
	PunchCooldownSeconds = CharacterStats.PunchCooldownSeconds;
	PunchHitStartFrame = CharacterStats.PunchHitStartFrame;
	PunchHitEndFrame = CharacterStats.PunchHitEndFrame;
	PunchHitBoxExtent = CharacterStats.PunchHitBoxExtent;
	PunchHitBoxHalfHeight = CharacterStats.PunchHitBoxHalfHeight;
	PunchStatusEffect = CharacterStats.PunchStatusEffect;
	bPunchDropsTeammateItem = CharacterStats.bPunchDropsTeammateItem;
	PunchFlashBlinkSeconds = CharacterStats.PunchFlashBlinkSeconds;
	PunchFlashEndBlinkSeconds = CharacterStats.PunchFlashEndBlinkSeconds;
	PunchFlashMaxAmount = CharacterStats.PunchFlashMaxAmount;
	PunchFlashEndAmountRatio = CharacterStats.PunchFlashEndAmountRatio;
}

void AYKPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	//상태이상 겉모습은 모든 화면에서 보여야 해서 서버·클라이언트 모두 받음
	StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKPlayerCharacter::HandleStatusVisualChanged);
	if (HasAuthority())
	{
		StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKPlayerCharacter::HandleRangedAttackStatusChanged);
		CarryComponent->OnPickupFinished.AddUObject(this, &AYKPlayerCharacter::HandlePickupFinished);
		PunchHitCollision->OnMeleeHit.AddUObject(this, &AYKPlayerCharacter::OnPunchHit);
	}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	//[테스트 UI] 화면이 있는 곳에서만 실행 중에 붙여 BP에 저장되지 않게 함. 제거 시 이 블록과 include를 삭제
	if (bShowTestUI && GetNetMode() != NM_DedicatedServer)
	{
		UYKTestStatusComponent* TestStatus = NewObject<UYKTestStatusComponent>(this, TEXT("TestStatus"));
		TestStatus->SpeedGaugeStyle = TestSpeedGaugeStyle;
		TestStatus->bShowStaminaRing = bShowStaminaRing;
		TestStatus->bShowSpeedGauge = bShowSpeedGauge;
		TestStatus->bShowCarryName = bShowCarryName;
		TestStatus->bShowPickupRing = bShowPickupRing;
		TestStatus->PressRingBlendSeconds = TestPressRingBlendSeconds;
		TestStatus->RegisterComponent();
	}
#endif
}

void AYKPlayerCharacter::StartPunch()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if ((!PunchAnimation && !LeftPunchAnimation) || Now < NextPunchTime || PunchMontage.IsValid())
	{
		return;
	}

	//주먹 박스가 손을 따라가야 해서 데디 서버에서도 모션을 틀고, 그 모션이 끝날 때 판정을 끝냄
	const float Rate = FMath::Max(0.1f, PunchPlayRate);
	const bool bLeftPunch = LeftPunchAnimation && (!PunchAnimation || FMath::RandBool());
	const FName HandBone = bLeftPunch ? TEXT("hand_l") : TEXT("hand_r");
	PunchHitCollision->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, HandBone);
	//손목 회전과 상관없이 위아래가 월드 기준이 되게 해서, 점프 중에도 아래쪽 상대에게 닿게 높이를 따로 키움
	PunchHitCollision->SetUsingAbsoluteRotation(true);
	PunchHitCollision->SetWorldRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	PunchHitCollision->SetBoxExtent(FVector(PunchHitBoxExtent, PunchHitBoxExtent, PunchHitBoxHalfHeight));
	UAnimSequence* PunchClip = bLeftPunch ? LeftPunchAnimation.Get() : PunchAnimation.Get();
	MC_PlayCombatAnimation(PunchClip, Rate, 0.18f, 0.18f);

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!AnimInstance || !AnimInstance->IsAnyMontagePlaying())
	{
		return;
	}

	NextPunchTime = Now + PunchCooldownSeconds;
	PunchReadyServerTime = static_cast<float>(NextPunchTime);
	//호스트 화면은 복제 알림이 오지 않아서 직접 예약함
	SchedulePunchReadyPop();
	PunchMontage = AnimInstance->GetCurrentActiveMontage();
	AnimInstance->OnMontageEnded.AddDynamic(this, &AYKPlayerCharacter::OnPunchMontageEnded);

	//팔을 뻗는 프레임 구간에서만 판정함. 재생 속도가 느리면 실제 시간도 그만큼 늘어남
	const double FrameRate = FMath::Max(1.0, PunchClip->GetSamplingFrameRate().AsDecimal());
	const float StartDelay = static_cast<float>(PunchHitStartFrame / FrameRate / Rate);
	PunchHitWindowSeconds = static_cast<float>(FMath::Max(1, PunchHitEndFrame - PunchHitStartFrame) / FrameRate / Rate);
	if (StartDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(PunchHitWindowTimer, this, &AYKPlayerCharacter::BeginPunchHitWindow, StartDelay, false);
	}
	else
	{
		BeginPunchHitWindow();
	}
}

void AYKPlayerCharacter::BeginPunchHitWindow()
{
	//켜는 순간 이미 주먹 안에 있는 대상도 바로 확인함
	PunchHitCollision->BeginHitTrace();
	//누리 서버: 위 확인 중에 OnPunchHit -> EndPunch로 주먹이 끝났으면 끝 예약과 돌진을 하지 않음
	if (!PunchMontage.IsValid())
	{
		return;
	}
	GetWorldTimerManager().SetTimer(PunchHitEndTimer, this, &AYKPlayerCharacter::EndPunchHitWindow, PunchHitWindowSeconds, false);
	//팔을 뻗는 순간 한 발 내디뎌 리치를 보완함
	StartAttackLunge(AttackLungeSpeed);
}

void AYKPlayerCharacter::EndPunchHitWindow()
{
	PunchHitCollision->EndHitTrace();
}

void AYKPlayerCharacter::OnPunchHit(AActor* OtherActor)
{
	//휘두르다 상태이상에 걸리면 남은 판정을 끝냄
	if (StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		EndPunch();
		return;
	}

	//누리 서버: 로비 샌드백은 흔들리고, 팀이 정해진 샌드백이면 팀 변경을 요청함
	if (AYKPunchingStand* PunchingStand = Cast<AYKPunchingStand>(OtherActor))
	{
		PunchingStand->ReceivePunch(this);
		return;
	}

	//주먹은 플레이어만 맞힘. 경찰은 맞지 않음
	AYKPlayerCharacter* Target = Cast<AYKPlayerCharacter>(OtherActor);
	if (!Target || Target == this || PunchHitActors.Contains(Target))
	{
		return;
	}

	//벽 너머 대상은 맞지 않게 둘 사이가 막혔는지 확인함
	FCollisionQueryParams SightParams;
	SightParams.AddIgnoredActor(this);
	SightParams.AddIgnoredActor(Target);
	//두 캐릭터가 들고 있는 아이템도 벽으로 보지 않게 제외함
	TArray<AActor*> AttachedActors;
	GetAttachedActors(AttachedActors);
	Target->GetAttachedActors(AttachedActors, false);
	SightParams.AddIgnoredActors(AttachedActors);
	if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, SightParams))
	{
		return;
	}

	//맞은 뒤 무적 시간 안이거나 이미 래그돌·기절 등 상태이상이면 효과를 걸지 않음
	if (Target->IsHitInvincible() || Target->StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return;
	}

	PunchHitActors.Add(Target);

	//같은 팀도 맞음. 팀원 아이템을 떨어뜨릴지는 설정으로 정함
	const AYKPlayerState* MyState = GetPlayerState<AYKPlayerState>();
	const AYKPlayerState* TargetState = Target->GetPlayerState<AYKPlayerState>();
	const bool bTeammate = MyState && TargetState && MyState->GetTeamId() != EYKTeam::None && MyState->GetTeamId() == TargetState->GetTeamId();
	if (!bTeammate || bPunchDropsTeammateItem)
	{
		//바닥이 없어도 떨어뜨려야 해서 쓰러질 때처럼 물리로 놓음
		Target->CarryComponent->ReleaseLastCarriedItem(EYKItemReleaseReason::Ragdoll);
	}
	Target->StatusEffectComponent->ApplyStatus(PunchStatusEffect);
	//=====================================
	// 희중 HUD관련 코드(기절횟수추가)
	// 실제로 기절시킨 경우에만 공격자 통계 증가
	if (PunchStatusEffect == EYKStatusEffect::Stunned)
	{
		if (AYKStealGameState* StealGameState =
			GetWorld()->GetGameState<AYKStealGameState>())
		{
			StealGameState->AddPlayerStatusEffect(
				GetPlayerState<APlayerState>()
			);
		}
	}
	//=====================================
	Target->StartHitInvincibility();
	//맞은 자리(때린 손 위치)에 피격 이펙트를 모든 화면에 재생함
	const FVector HitLocation = PunchHitCollision->GetComponentLocation();
	Target->MC_PlayPunchHitEffect(HitLocation, (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
	//주먹은 기절 Light 대신 Heavy 피격 모션을 전신으로 틂
	Target->MC_PlayPunchHitReact();

	UE_LOG(LogTemp, Log, TEXT("[Punch][Server] %s hit %s (Teammate=%d)."), *GetName(), *Target->GetName(), bTeammate ? 1 : 0);
}

bool AYKPlayerCharacter::IsHitInvincible() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < HitInvincibleEndTime;
}

void AYKPlayerCharacter::StartHitInvincibility()
{
	if (!HasAuthority())
	{
		return;
	}
	HitInvincibleEndTime = GetWorld()->GetTimeSeconds() + HitInvincibleSeconds;
	//상태가 적용된 피격은 상태 변경 통지에서 처리한다. 대시처럼 즉시 상태가 없는 피격은 여기서 울린다.
	if (StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None)
	{
		PlayVictimCry(EYKStatusEffect::None);
	}
	MC_PlayPunchFlash();
}

void AYKPlayerCharacter::PlayVictimCry(EYKStatusEffect Status)
{
	//춤과 빙결은 각 상태의 전용 소리만 재생한다.
	if (Status == EYKStatusEffect::Dancing || Status == EYKStatusEffect::Frozen)
	{
		return;
	}

	const bool bShock = Status == EYKStatusEffect::Shocked;
	USoundBase* Sound = CatHitSound;
	if (bShock)
	{
		//서버에서 한 번 골라 감전된 고양이 주변의 모든 청자에게 같은 울음을 전달한다.
		Sound = CatShockSounds.IsEmpty() ? nullptr : CatShockSounds[FMath::RandHelper(CatShockSounds.Num())].Get();
	}
	if (Sound)
	{
		MC_PlayVictimCry(Sound, GetActorLocation(), bShock);
	}
}

void AYKPlayerCharacter::MC_PlayVictimCry_Implementation(USoundBase* Sound, FVector_NetQuantize Location, bool bShock)
{
	if (GetNetMode() != NM_DedicatedServer && Sound)
	{
		//일반 피격은 큐 자체의 감쇠를 쓰고, 감전 단일 음원에는 전투 감쇠를 적용한다.
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, 1.f, 1.f, 0.f, bShock ? CatShockAttenuation.Get() : nullptr);
	}

	//맞은 캐릭터를 직접 조종하는 플레이어의 카메라만 흔듦
	if (HitCameraShake && IsLocallyControlled())
	{
		const APlayerController* PlayerController = Cast<APlayerController>(GetController());
		if (PlayerController && PlayerController->PlayerCameraManager)
		{
			PlayerController->PlayerCameraManager->StartCameraShake(HitCameraShake, HitCameraShakeScale);
		}
	}
}

void AYKPlayerCharacter::MC_PlayPunchFlash_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer || !PunchFlashMaterial || !GetMesh())
	{
		return;
	}

	if (!PunchFlashInstance)
	{
		PunchFlashInstance = UMaterialInstanceDynamic::Create(PunchFlashMaterial, this);
	}
	//원래 머티리얼은 두고 그 위에 흰색을 덧씌워 맞는 즉시 가장 밝게 보이게 함
	PunchFlashStartTime = GetWorld()->GetTimeSeconds();
	PunchFlashLastUpdateTime = PunchFlashStartTime;
	PunchFlashBlinkPhase = 0.0;
	PunchFlashInstance->SetScalarParameterValue(TEXT("Amount"), PunchFlashMaxAmount);
	GetMesh()->SetOverlayMaterial(PunchFlashInstance);
	GetWorldTimerManager().SetTimer(PunchFlashTimer, this, &AYKPlayerCharacter::UpdatePunchFlash, 1.0f / 60.0f, true);
}

void AYKPlayerCharacter::UpdatePunchFlash()
{
	const float Alpha = static_cast<float>((GetWorld()->GetTimeSeconds() - PunchFlashStartTime) / HitInvincibleSeconds);
	if (Alpha >= 1.0f || !PunchFlashInstance)
	{
		FinishPunchFlash();
		return;
	}
	//켜짐과 꺼짐을 번갈아 깜빡이고, 끝에 가까울수록 간격이 짧아져 빨라짐. 처음엔 거의 그대로이다가 뒤쪽에서 몰아서 빨라지게 제곱 곡선을 씀
	const double Now = GetWorld()->GetTimeSeconds();
	const float BlinkSeconds = FMath::Lerp(PunchFlashBlinkSeconds, PunchFlashEndBlinkSeconds, Alpha * Alpha);
	PunchFlashBlinkPhase += (Now - PunchFlashLastUpdateTime) / FMath::Max(0.01f, BlinkSeconds);
	PunchFlashLastUpdateTime = Now;
	//첫 구간은 켜짐. 밝기는 같은 비율로 곱해 줄여서 눈에는 처음부터 고르게 어두워지는 것처럼 보이게 함
	const bool bBlinkOn = FMath::FloorToInt(PunchFlashBlinkPhase) % 2 == 0;
	PunchFlashInstance->SetScalarParameterValue(TEXT("Amount"), bBlinkOn ? PunchFlashMaxAmount * FMath::Pow(FMath::Max(PunchFlashEndAmountRatio, KINDA_SMALL_NUMBER), Alpha) : 0.0f);
}

void AYKPlayerCharacter::FinishPunchFlash()
{
	GetWorldTimerManager().ClearTimer(PunchFlashTimer);
	if (GetMesh() && PunchFlashInstance && GetMesh()->GetOverlayMaterial() == PunchFlashInstance)
	{
		GetMesh()->SetOverlayMaterial(nullptr);
	}
}

void AYKPlayerCharacter::StartAttackLunge(float Speed)
{
	if (Speed <= 0.0f)
	{
		return;
	}
	//서버와 때리는 클라이언트가 같은 속도로 내디뎌서 위치 보정이 튀지 않게 함. 호스트는 서버에서 바로 처리됨
	ApplyAttackLunge(Speed);
	if (!IsLocallyControlled())
	{
		STC_AttackLunge(Speed);
	}
}

void AYKPlayerCharacter::STC_AttackLunge_Implementation(float Speed)
{
	ApplyAttackLunge(Speed);
}

void AYKPlayerCharacter::ApplyAttackLunge(float Speed)
{
	//땅과 공중 모두 내디딤. 수평 속도만 덮어써서 위아래 움직임은 그대로 둠
	LaunchCharacter(GetActorForwardVector() * Speed, true, false);
}

void AYKPlayerCharacter::OnPunchMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	//다른 모션이 끝난 알림이면 무시함
	if (Montage != PunchMontage.Get())
	{
		return;
	}

	EndPunch();
}

void AYKPlayerCharacter::EndPunch()
{
	GetWorldTimerManager().ClearTimer(PunchHitWindowTimer);
	GetWorldTimerManager().ClearTimer(PunchHitEndTimer);
	if (PunchHitCollision)
	{
		PunchHitCollision->EndHitTrace();
	}
	PunchHitActors.Reset();

	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->OnMontageEnded.RemoveDynamic(this, &AYKPlayerCharacter::OnPunchMontageEnded);
	}
	PunchMontage.Reset();
}

void AYKPlayerCharacter::HandleRangedAttackStatusChanged(EYKStatusEffect NewStatus)
{
	if (NewStatus != EYKStatusEffect::None && !bApplyingDelayedDashStun)
	{
		PlayVictimCry(NewStatus);
	}
	//전기총 감전은 상태 종류(Shocked)로 바로 구분함
	const bool bStunGunHit = NewStatus == EYKStatusEffect::Shocked;
	if (bStunGunEffectActive != bStunGunHit)
	{
		if (bStunGunHit)
		{
			//맞닿아 옮은 감전은 옮긴 쪽이 끝 시각을 먼저 넣어 둠. 직격이면 내 감전 시간으로 정함
			if (StunEndsAt == 0.0)
			{
				StunEndsAt = GetWorld()->GetTimeSeconds() + CharacterStats.ShockDurationSeconds;
			}
			GetWorldTimerManager().SetTimer(StunContactTimer, this, &AYKPlayerCharacter::SpreadStunOnContact, 0.04f, true);
		}
		else
		{
			StunEndsAt = 0.0;
			GetWorldTimerManager().ClearTimer(StunContactTimer);
			StunContacts.Reset();
		}
		bStunGunEffectActive = bStunGunHit;
		if (GetNetMode() != NM_DedicatedServer)
		{
			OnRep_StunGunEffectActive();
		}
		ForceNetUpdate();
	}

	if (bStunGunHit)
	{
		CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Ragdoll);
	}

	if (NewStatus != EYKStatusEffect::None)
	{
		GetWorldTimerManager().ClearTimer(RangedFireTimer);
	}
}

void AYKPlayerCharacter::StartRangedAttack(AYKBaseWeapon* Weapon)
{
	AYKRangedWeapon* Gun = Cast<AYKRangedWeapon>(Weapon);
	if (!Gun)
	{
		Weapon->Attack();
		return;
	}
	if (GetWorldTimerManager().IsTimerActive(RangedFireTimer) || !Gun->CanAttack())
	{
		return;
	}

	const TWeakObjectPtr<AYKRangedWeapon> ExpectedWeapon(Gun);
	UAnimSequence* Clip = RangedFireAnimation;
	if (!Clip || Clip->GetPlayLength() <= 0.f || Clip->RateScale <= 0.f)
	{
		//사용 가능한 정방향 클립이 없으면 기존 즉시 발사를 유지함
		UE_LOG(LogTemp, Warning, TEXT("[RangedFire] Invalid firing clip on %s"), *GetName());
		PerformRangedAttack(ExpectedWeapon);
		return;
	}

	const float Rate = FMath::Max(0.1f, RangedPlayRate);
	//서버는 클립에 배치한 첫 Fire 시각을 실제 재생 속도에 맞춰 발사 시각으로 환산함
	static const FName FireNotifyName(TEXT("Fire"));
	const FAnimNotifyEvent* FireNotify = Clip->Notifies.FindByPredicate([](const FAnimNotifyEvent& Event)
	{
		return Event.NotifyName == FireNotifyName;
	});
	const float FireTime = FireNotify ? FireNotify->GetTriggerTime()
		: Clip->GetPlayLength() * FMath::Clamp(RangedFireFraction, 0.01f, 0.99f);
	const float Delay = FireTime / (Rate * Clip->RateScale);
	MC_PlayCombatAnimation(Clip, Rate);
	//쏘는 모션 동안만 발사 소켓에 붙이고 모션 길이가 지나면 평소 소켓으로 되돌림
	SetRangedFireSocket(ExpectedWeapon, true);
	const FTimerDelegate EndFireSocket = FTimerDelegate::CreateUObject(this, &AYKPlayerCharacter::SetRangedFireSocket, ExpectedWeapon, false);
	GetWorldTimerManager().SetTimer(RangedFireSocketTimer, EndFireSocket, Clip->GetPlayLength() / (Rate * Clip->RateScale), false);
	if (Delay <= 0.f)
	{
		PerformRangedAttack(ExpectedWeapon);
		return;
	}
	const FTimerDelegate Fire = FTimerDelegate::CreateUObject(this, &AYKPlayerCharacter::PerformRangedAttack, ExpectedWeapon);
	GetWorldTimerManager().SetTimer(RangedFireTimer, Fire, Delay, false);
}

void AYKPlayerCharacter::PerformRangedAttack(TWeakObjectPtr<AYKRangedWeapon> ExpectedWeapon)
{
	AYKRangedWeapon* Gun = ExpectedWeapon.Get();
	if (!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None ||
		!Gun || GetCarriedItem() != Gun || Gun->ItemState != EYKItemState::Carried ||
		Gun->GetAttachParentActor() != this || !Gun->CanAttack())
	{
		return;
	}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	//무기가 판정에 사용할 조준 방향을 발사 직전 서버에서 기록함
	const FRotator Aim = GetBaseAimRotation().GetNormalized();
	UE_LOG(LogTemp, Log, TEXT("[RangedFire][Server] Pawn=%s Weapon=%s Pitch=%.2f Yaw=%.2f DirectionZ=%.3f"),
		*GetName(), *Gun->GetName(), Aim.Pitch, Aim.Yaw, Aim.Vector().Z);
#endif
	Gun->Attack();
}

void AYKPlayerCharacter::SetRangedFireSocket(TWeakObjectPtr<AYKRangedWeapon> Weapon, bool bFiring)
{
	AYKRangedWeapon* Gun = Weapon.Get();
	if (!Gun)
	{
		return;
	}

	Gun->SetFiring(bFiring);
	//떨어뜨린 무기는 운반 목록에 없어서 다시 붙지 않음. 다음에 주우면 평소 소켓에 붙음
	CarryComponent->ReattachCarriedItems();
}

bool AYKPlayerCharacter::ReceiveMeleeHit()
{
	if (!HasAuthority() || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return false;
	}

	if (LightHitAnimation)
	{
		MC_PlayCombatAnimation(LightHitAnimation, 1.f);
	}
	return true;
}

void AYKPlayerCharacter::MC_PlayPunchHitReact_Implementation()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !PunchHitAnimation)
	{
		return;
	}
	//기절 Light가 먼저 시작됐어도 같은 전신 슬롯에서 덮어써 Heavy가 남음
	PunchHitReactMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(PunchHitAnimation, TEXT("FullBody"), 0.05f, 0.2f, 0.75f);
}

void AYKPlayerCharacter::MC_PlayCombatAnimation_Implementation(UAnimSequence* Animation, float PlayRate, float BlendOutSeconds, float BlendInSeconds, bool bFullBody, float ReleaseFraction)
{
	//무기 콜리전이 칼 위치를 따라가야 해서 데디 서버에서도 재생함
	if (!Animation)
	{
		return;
	}

	//서버가 고른 공격 클립을 상체 슬롯에서 재생함
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		//칼 모션은 걸으면서 휘두르게 상체 슬롯, 하체까지 움직이는 모션은 전신 슬롯에서 틂
		UAnimMontage* Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, bFullBody ? TEXT("FullBody") : TEXT("DefaultSlot"), BlendInSeconds, BlendOutSeconds, PlayRate);
		if (!bFullBody || !Montage)
		{
			return;
		}

		//전신 공격은 정한 비율까지 제자리에 서고, 그 뒤 남은 길이 동안 섞어 빠지면서 다시 움직일 수 있게 함
		//서버·클라이언트 모두 이 멀티캐스트에서 같은 시간을 계산함
		const float AssetRate = FMath::IsNearlyZero(Animation->RateScale) ? 1.f : FMath::Abs(Animation->RateScale);
		const float Duration = Animation->GetPlayLength() / (AssetRate * FMath::Max(0.1f, PlayRate));
		const float Release = FMath::Clamp(ReleaseFraction >= 0.0f ? ReleaseFraction : FullBodyAttackReleaseFraction, 0.0f, 1.0f);
		AttackMoveLockEndTime = GetWorld()->GetTimeSeconds() + Duration * Release;
		FullBodyAttackMontage = Montage;
		const float BlendOut = FMath::Max(0.05f, Duration * (1.0f - Release));
		GetWorldTimerManager().SetTimer(FullBodyAttackReleaseTimer, FTimerDelegate::CreateWeakLambda(this, [this, BlendOut]()
		{
			UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
			if (Anim && FullBodyAttackMontage.IsValid() && Anim->Montage_IsPlaying(FullBodyAttackMontage.Get()))
			{
				Anim->Montage_Stop(BlendOut, FullBodyAttackMontage.Get());
			}
		}), FMath::Max(0.01f, Duration * Release), false);
	}
}

bool AYKPlayerCharacter::IsAttackMoveLocked() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < AttackMoveLockEndTime;
}

FRotator AYKPlayerCharacter::GetBaseAimRotation() const
{
	//3인칭 카메라 각도(아래로 30~40도)를 쓰면 총알이 바닥으로 꺾여 나가서, 몸이 바라보는 수평 방향만 씀
	return FRotator(0.0, GetActorRotation().Yaw, 0.0);
}

double AYKPlayerCharacter::GetServerTimeSeconds() const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

void AYKPlayerCharacter::ApplyTrapEffect(EYKTrapEffect Effect, float Duration, float SlowMultiplier)
{
	if (!HasAuthority() || Effect == EYKTrapEffect::None || Duration <= 0.f)
	{
		return;
	}
	const double EndsAt = GetServerTimeSeconds() + Duration;
	const EYKTrapEffect Current = GetActiveTrapEffect();
	//묶여 있는 동안 감속은 무시하고, 같은 효과면 더 늦게 끝나는 쪽만 남김
	if (Current == EYKTrapEffect::Rooted && Effect == EYKTrapEffect::Slowed)
	{
		return;
	}
	if (Current == Effect && EndsAt <= TrapEffectEndsAt)
	{
		return;
	}
	TrapEffect = Effect;
	TrapEffectEndsAt = EndsAt;
	TrapSlowMultiplier = FMath::Clamp(SlowMultiplier, 0.f, 1.f);
	if (Effect == EYKTrapEffect::Rooted)
	{
		//밟는 순간 미끄러지지 않게 수평 속도와 진행 중인 대시를 멈춤
		if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(GetCharacterMovement()))
		{
			Movement->StopDash();
			Movement->Velocity.X = 0.0;
			Movement->Velocity.Y = 0.0;
		}
	}
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[Trap][Server] %s Effect=%s Duration=%.2f Slow=%.2f"), *GetName(), *UEnum::GetValueAsString(Effect), Duration, TrapSlowMultiplier);
}

EYKTrapEffect AYKPlayerCharacter::GetActiveTrapEffect() const
{
	return TrapEffect != EYKTrapEffect::None && GetServerTimeSeconds() < TrapEffectEndsAt ? TrapEffect : EYKTrapEffect::None;
}

float AYKPlayerCharacter::GetTrapSpeedMultiplier() const
{
	switch (GetActiveTrapEffect())
	{
	case EYKTrapEffect::Rooted:
		return 0.f;
	case EYKTrapEffect::Slowed:
		return TrapSlowMultiplier;
	default:
		return 1.f;
	}
}

bool AYKPlayerCharacter::CanJumpInternal_Implementation() const
{
	return !IsTrapRooted() && Super::CanJumpInternal_Implementation();
}

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
void AYKPlayerCharacter::DebugApplyStunGun()
{
	//실제 전기총 직격처럼 무적이면 건너뛰고, 감전되면 무적을 줌
	if (HasAuthority() && !IsHitInvincible())
	{
		StatusEffectComponent->ApplyStatusFor(EYKStatusEffect::Shocked, CharacterStats.ShockDurationSeconds);
		if (bStunGunEffectActive)
		{
			StartHitInvincibility();
		}
	}
}
#endif

void AYKPlayerCharacter::SpreadStunOnContact()
{
	if (StunEndsAt <= GetWorld()->GetTimeSeconds())
	{
		return;
	}
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	TArray<FOverlapResult> Hits;
	// Include the small gap left by blocking character capsules.
	GetWorld()->OverlapMultiByObjectType(Hits, Capsule->GetComponentLocation(), Capsule->GetComponentQuat(),
		FCollisionObjectQueryParams(ECC_Pawn), Capsule->GetCollisionShape(3.f),
		FCollisionQueryParams(SCENE_QUERY_STAT(StunContact), false, this));
	TSet<TWeakObjectPtr<AYKPlayerCharacter>> Touching;
	for (const FOverlapResult& Hit : Hits)
	{
		AYKPlayerCharacter* Other = Cast<AYKPlayerCharacter>(Hit.GetActor());
		if (!Other || Hit.GetComponent() != Other->GetCapsuleComponent())
		{
			continue;
		}
		Touching.Add(Other);
		//직격과 같이 피격 무적인 대상은 건너뜀
		if (!StunContacts.Contains(Other) && !Other->IsHitInvincible()
			&& Other->StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None)
		{
			//옮은 감전은 처음 감전된 사람과 같은 시각에 풀리게 남은 시간만큼 검
			Other->StunEndsAt = StunEndsAt;
			Other->StatusEffectComponent->ApplyStatusFor(EYKStatusEffect::Shocked, static_cast<float>(StunEndsAt - GetWorld()->GetTimeSeconds()));
			if (Other->bStunGunEffectActive)
			{
				Other->StunContacts.Add(this);
				//직격처럼 감전이 걸린 대상에게 피격 무적을 줌
				Other->StartHitInvincibility();
			}
			else
			{
				Other->StunEndsAt = 0.0;
			}
		}
	}
	StunContacts = MoveTemp(Touching);
}

void AYKPlayerCharacter::UpdateStunFade()
{
	const double Elapsed = GetWorld()->GetTimeSeconds() - StunFadeStartedAt;
	const float Remaining = FMath::Clamp(1.f - static_cast<float>(Elapsed) / StunFadeSeconds, 0.f, 1.f);
	if (StunOverlay)
	{
		StunOverlay->SetScalarParameterValue(TEXT("Amount"), StunOverlayAmount * Remaining);
	}
	if (Remaining <= 0.f)
	{
		StunElectricity->DeactivateImmediate();
		if (StunOverlay && GetMesh()->GetOverlayMaterial() == StunOverlay)
		{
			GetMesh()->SetOverlayMaterial(nullptr);
		}
		GetWorldTimerManager().ClearTimer(StunFadeTimer);
	}
}

void AYKPlayerCharacter::OnRep_StunGunEffectActive()
{
	if (!bStunGunEffectActive)
	{
		StunAudio->FadeOut(StunFadeSeconds, 0.f);
		if (StunShakeMesh && StunOverlay && !GetMesh()->GetOverlayMaterial())
		{
			GetMesh()->SetOverlayMaterial(StunOverlay);
		}
		StopStunShake();
		StunElectricity->SetCustomTimeDilation(4.f);
		StunElectricity->Deactivate();
		StunFadeStartedAt = GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(StunFadeTimer, this, &AYKPlayerCharacter::UpdateStunFade, 1.f / 60.f, true);
		return;
	}

	GetWorldTimerManager().ClearTimer(StunFadeTimer);
	if (StunOverlay && GetMesh()->GetOverlayMaterial() == StunOverlay)
	{
		GetMesh()->SetOverlayMaterial(nullptr);
	}
	if (!StunOverlay && StunOverlayMaterial)
	{
		StunOverlay = UMaterialInstanceDynamic::Create(StunOverlayMaterial, this);
	}
	if (StunOverlay)
	{
		StunOverlayMaterial->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Amount")), StunOverlayPeak);
		StunOverlayAmount = 0.f;
		StunOverlay->SetScalarParameterValue(TEXT("Amount"), 0.f);
	}
	StunElectricity->SetCustomTimeDilation(1.f);
	StunElectricity->Activate(true);
	StunAudio->Play();
	USkeletalMeshComponent* Body = GetMesh();
	Body->bPauseAnims = true;
	if (StunShakeMesh || !Body->IsVisible() || !Body->GetSkeletalMeshAsset())
	{
		return;
	}

	//원본의 본 자세를 공유하는 표시용 메시만 흔들어 소켓과 이동 보정을 보존함
	StunShakeMesh = NewObject<USkeletalMeshComponent>(this);
	StunShakeMesh->SetupAttachment(Body);
	StunShakeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StunShakeMesh->SetGenerateOverlapEvents(false);
	StunShakeMesh->SetCanEverAffectNavigation(false);
	StunShakeMesh->SetSkeletalMeshAsset(Body->GetSkeletalMeshAsset());
	for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
	{
		StunShakeMesh->SetMaterial(Slot, Body->GetMaterial(Slot));
	}
	StunShakeMesh->SetLeaderPoseComponent(Body);
	StunShakeMesh->RegisterComponent();
	StunShakeMesh->SetOverlayMaterial(StunOverlay ? StunOverlay.Get() : Body->GetOverlayMaterial());
	UE_LOG(LogTemp, Display, TEXT("[StunVisual] %s overlay=%s parent=%s peak=%.2f"),
		*GetName(), *GetNameSafe(StunShakeMesh->GetOverlayMaterial()), *GetPathNameSafe(StunOverlayMaterial), StunOverlayPeak);
	Body->SetVisibility(false, false);
	StunShakeStartedAt = GetWorld()->GetTimeSeconds();
	UpdateStunShake();
	GetWorldTimerManager().SetTimer(StunShakeTimer, this, &AYKPlayerCharacter::UpdateStunShake, 1.0f / 60.0f, true);
}

void AYKPlayerCharacter::UpdateStunShake()
{
	const double Elapsed = GetWorld()->GetTimeSeconds() - StunShakeStartedAt;
	const double Offset = 1.5 * FMath::Cos(Elapsed * 2.0 * PI * 16.0);
	//부모 메시의 축이 아닌 캐릭터의 좌우 방향으로 표시 위치만 이동함
	StunShakeMesh->SetWorldLocation(GetMesh()->GetComponentLocation() + GetActorRightVector() * Offset);
	if (StunOverlay)
	{
		const float Rise = FMath::Clamp(static_cast<float>(Elapsed - StunOverlayLeadIn) / StunOverlayRiseSeconds, 0.f, 1.f);
		const AGameStateBase* GameState = GetWorld()->GetGameState();
		const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
		const float Recovery = StunEndsAt > 0.0
			? FMath::Clamp(static_cast<float>(StunEndsAt - ServerNow) / StunOverlayRecoverySeconds, 0.f, 1.f) : 1.f;
		StunOverlayAmount = StunOverlayPeak * Rise * FMath::Lerp(0.2f, 1.f, Recovery);
		StunOverlay->SetScalarParameterValue(TEXT("Amount"), StunOverlayAmount);
	}
}

void AYKPlayerCharacter::StopStunShake()
{
	GetWorldTimerManager().ClearTimer(StunShakeTimer);
	if (StunShakeMesh)
	{
		StunShakeMesh->DestroyComponent();
		StunShakeMesh = nullptr;
		GetMesh()->SetVisibility(true, false);
	}
	GetMesh()->bPauseAnims = StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::Frozen;
}

void AYKPlayerCharacter::HandleStatusVisualChanged(EYKStatusEffect NewStatus)
{
	if (HasAuthority() && NewStatus == EYKStatusEffect::Frozen)
	{
		MulticastPlayFrozenSound(FMath::FRandRange(0.2f, 3.8f));
	}
	if (HasAuthority() && NewStatus == EYKStatusEffect::Dancing)
	{
		const int32 DanceIndex = DanceAnimations.IsEmpty() ? INDEX_NONE : FMath::RandRange(0, DanceAnimations.Num() - 1);
		MulticastPlayDance(DanceIndex, FMath::FRand());
	}
	//데디 서버는 화면이 없어서 연출하지 않음
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	//이전 상태 연출을 먼저 정리하고 새 상태 연출을 켬
	StopFrozenVisual();
	//춤은 서버가 고른 번호를 받아 시작하므로 여기서는 끝날 때만 멈춤
	if (NewStatus != EYKStatusEffect::Dancing)
	{
		if (DanceAudio->IsPlaying())
		{
			DanceAudio->FadeOut(0.3f, 0.f);
		}
		StopDanceVisual();
	}
	if (NewStatus == EYKStatusEffect::Frozen)
	{
		StartFrozenVisual();
	}
	//기절하면 피격 모션을 틀고, 풀리면 남은 모션을 끊음. 춤은 위에서 따로 멈춰서 회복 때만 슬롯을 멈춤
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	//주먹 Heavy 피격 모션이 이미 재생 중이면 Light로 덮지 않음
	const bool bPunchHitReactPlaying = AnimInstance && PunchHitReactMontage.IsValid() && AnimInstance->Montage_IsPlaying(PunchHitReactMontage.Get());
	if (AnimInstance && NewStatus == EYKStatusEffect::Stunned && HitReactAnimation && !bPunchHitReactPlaying)
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(HitReactAnimation, TEXT("FullBody"), 0.05f, 0.2f);
	}
	else if (AnimInstance && NewStatus == EYKStatusEffect::None)
	{
		AnimInstance->StopSlotAnimation(0.2f, TEXT("FullBody"));
	}
}

void AYKPlayerCharacter::MulticastPlayFrozenSound_Implementation(float StartSeconds)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (USoundBase* Sound = FrozenSound.LoadSynchronous())
	{
		if (UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation(),
			FRotator::ZeroRotator, 1.0f, 1.0f, StartSeconds))
		{
			Audio->StopDelayed(1.0f);
		}
	}
}

void AYKPlayerCharacter::MulticastPlayDance_Implementation(int32 DanceIndex, float MusicStartFraction)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Music = DanceMusic.LoadSynchronous())
	{
		// 서버가 고른 같은 위치를 루프 음원의 실제 길이에 맞춰 초로 변환한다.
		const USoundWave* Wave = Cast<USoundWave>(Music);
		const float StartSeconds = Wave ? MusicStartFraction * FMath::Max(0.f, Wave->Duration - 0.01f) : 0.f;
		DanceAudio->SetSound(Music);
		DanceAudio->FadeIn(0.3f, 1.f, StartSeconds);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not load dance music: %s"), *DanceMusic.ToString());
	}
	if (!DanceAnimations.IsValidIndex(DanceIndex))
	{
		return;
	}
	//상태가 풀릴 때까지 끊기지 않게 충분히 반복함. 끝나는 시점은 상태이상 시간이 정함
	//DefaultSlot은 상체만 덮으므로 다리까지 움직이는 전신 슬롯에서 재생함
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		DanceMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(DanceAnimations[DanceIndex], TEXT("FullBody"), 0.2f, 0.2f, 1.0f, 1000);
	}
}

void AYKPlayerCharacter::StopDanceVisual()
{
	if (!DanceMontage)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Stop(0.2f, DanceMontage);
	}
	DanceMontage = nullptr;
}

void AYKPlayerCharacter::StartFrozenVisual()
{
	//맞은 순간 자세 그대로 멈춤
	GetMesh()->bPauseAnims = true;

	if (!FrozenIceMesh)
	{
		return;
	}
	if (!FrozenIceComponent)
	{
		//애니메이션을 따라가지 않게 몸 메시가 아니라 캡슐에 붙임. 충돌·그림자 없이 겉모습만 그림
		FrozenIceComponent = NewObject<UStaticMeshComponent>(this, TEXT("FrozenIce"));
		FrozenIceComponent->SetupAttachment(GetCapsuleComponent());
		FrozenIceComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FrozenIceComponent->SetCastShadow(false);
		FrozenIceComponent->RegisterComponent();
	}
	FrozenIceComponent->SetStaticMesh(FrozenIceMesh);
	if (FrozenIceMaterial)
	{
		for (int32 Slot = 0; Slot < FrozenIceComponent->GetNumMaterials(); ++Slot)
		{
			FrozenIceComponent->SetMaterial(Slot, FrozenIceMaterial);
		}
	}

	//메시 모양과 상관없이 높이는 캐릭터 키, 앞뒤·좌우 폭은 캐릭터 너비에 각각 맞춰서 몸을 감싸는 덩어리가 되게 함
	//크기는 세 방향에 같은 랜덤 배율을 곱해 조금씩 다르게 함
	const FBoxSphereBounds MeshBounds = FrozenIceMesh->GetBounds();
	const FVector MeshSize = (MeshBounds.BoxExtent * 2.0f).ComponentMax(FVector(KINDA_SMALL_NUMBER));
	const float CharacterHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.0f;
	const float CharacterWidth = GetCapsuleComponent()->GetScaledCapsuleRadius() * 2.0f * FrozenIceWidthRatio;
	const float SizeRatio = FMath::FRandRange(FMath::Min(FrozenIceMinSizeRatio, FrozenIceMaxSizeRatio), FMath::Max(FrozenIceMinSizeRatio, FrozenIceMaxSizeRatio));
	const FVector Scale = FVector(CharacterWidth / MeshSize.X, CharacterWidth / MeshSize.Y, CharacterHeight / MeshSize.Z) * SizeRatio;
	const FRotator Rotation(FMath::FRandRange(-FrozenIceMaxTiltDegrees, FrozenIceMaxTiltDegrees), FMath::FRandRange(0.0f, 360.0f),
		FMath::FRandRange(-FrozenIceMaxTiltDegrees, FrozenIceMaxTiltDegrees));
	FrozenIceComponent->SetRelativeRotation(Rotation);
	FrozenIceComponent->SetRelativeScale3D(Scale);
	//메시 중심이 원점이 아니어도 캡슐 가운데에 오게 맞춤
	FrozenIceComponent->SetRelativeLocation(-Rotation.RotateVector(MeshBounds.Origin * Scale));
	FrozenIceComponent->SetVisibility(true);
}

void AYKPlayerCharacter::StopFrozenVisual()
{
	GetMesh()->bPauseAnims = bStunGunEffectActive;
	if (FrozenIceComponent)
	{
		FrozenIceComponent->SetVisibility(false);
	}
}
