#include "AI/Police/YKAIPoliceCharacter.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "AI/Police/YKAIPoliceController.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "BrainComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/YKMeleeHitBoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Components/DecalComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

//공격 돌진 루트 모션 이름임. 스턴 등으로 끊길 때 이 이름으로 찾아서 지움
static const TCHAR* const LungeRootMotionName = TEXT("PoliceLunge");

AYKAIPoliceCharacter::AYKAIPoliceCharacter()
{
	//상태이상 겉모습은 플레이어와 같은 에셋을 씀. 캡슐에 붙여 몸 애니메이션과 상관없이 자리를 지킴
	StatusElectricity = CreateDefaultSubobject<UNiagaraComponent>(TEXT("StatusElectricity"));
	StatusElectricity->SetupAttachment(GetCapsuleComponent());
	StatusElectricity->SetAutoActivate(false);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ElectricityAsset(TEXT("/Game/AYoink/Maps/SoStylized/Effects/Systems/NS_Cat_StunElectricity.NS_Cat_StunElectricity"));
	StatusElectricity->SetAsset(ElectricityAsset.Object);

	StatusAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("StatusAudio"));
	StatusAudio->SetupAttachment(GetCapsuleComponent());
	StatusAudio->SetAutoActivate(false);

	FrozenIce = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrozenIce"));
	FrozenIce->SetupAttachment(GetCapsuleComponent());
	FrozenIce->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FrozenIce->SetCanEverAffectNavigation(false);
	FrozenIce->SetCastShadow(false);
	FrozenIce->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> IceMesh(TEXT("/Game/Marketplace/LPRiverForest/Meshes/Rocks/SM_LPRock01.SM_LPRock01"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceMaterial(TEXT("/Game/AYoink/Characters/Materials/M_FrozenIceChunk.M_FrozenIceChunk"));
	FrozenIce->SetStaticMesh(IceMesh.Object);
	FrozenIce->SetMaterial(0, IceMaterial.Object);

	//캡슐 꼭대기 조금 위에서 별 3개가 빙글빙글 돎
	DizzyStars = CreateDefaultSubobject<USceneComponent>(TEXT("DizzyStars"));
	DizzyStars->SetupAttachment(GetCapsuleComponent());
	DizzyStars->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StarMesh(TEXT("/Game/Marketplace/PickupAssets-FREE28StylizedCollectiblesPack/MS_Star.MS_Star"));
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UStaticMeshComponent* Star = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DizzyStar%d"), Index));
		Star->SetupAttachment(DizzyStars);
		Star->SetStaticMesh(StarMesh.Object);
		Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Star->SetCanEverAffectNavigation(false);
		Star->SetCastShadow(false);
		Star->SetHiddenInGame(true);
		//MS_Star는 피벗이 메시 중심에서 떨어져 있어서 중심을 빼서 원 위에 놓음. 납작한 면이 바깥을 봄
		const float StarScale = 0.2f;
		const FRotator Around(0.0f, Index * 120.0f, 0.0f);
		const FVector Center = StarMesh.Object ? StarMesh.Object->GetBounds().Origin : FVector::ZeroVector;
		Star->SetRelativeScale3D(FVector(StarScale));
		Star->SetRelativeRotation(Around);
		Star->SetRelativeLocation(Around.RotateVector(FVector(0.0f, 30.0f, 0.0f) - Center * StarScale));
	}
	DizzyStarsRotation = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("DizzyStarsRotation"));
	DizzyStarsRotation->SetUpdatedComponent(DizzyStars);
	DizzyStarsRotation->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
	DizzyStarsRotation->SetAutoActivate(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> StunLoopAsset(TEXT("/Game/AYoink/Audio/SW_Cat_StunLoop.SW_Cat_StunLoop"));
	static ConstructorHelpers::FObjectFinder<USoundBase> DanceMusicAsset(TEXT("/Game/AYoink/Audio/SW_Cat_DanceMusic.SW_Cat_DanceMusic"));
	static ConstructorHelpers::FObjectFinder<USoundBase> FrozenSoundAsset(TEXT("/Game/AYoink/Audio/SW_FrozenIce.SW_FrozenIce"));
	StunLoopSound = StunLoopAsset.Object;
	DanceMusic = DanceMusicAsset.Object;
	FrozenSound = FrozenSoundAsset.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StunOverlayAsset(TEXT("/Game/AYoink/Characters/Materials/M_Cat_StunOverlay.M_Cat_StunOverlay"));
	StunOverlayMaterial = StunOverlayAsset.Object;

	LookAroundAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("LookAroundAudio"));
	LookAroundAudio->SetupAttachment(GetRootComponent());
	LookAroundAudio->bAutoActivate = false;
	LookAroundAudio->bStopWhenOwnerDestroyed = true;

	AttackSwingAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("AttackSwingAudio"));
	AttackSwingAudio->SetupAttachment(GetRootComponent());
	AttackSwingAudio->bAutoActivate = false;
	AttackSwingAudio->bStopWhenOwnerDestroyed = true;

	//반복음과 명중 음원을 기본으로 넣고 BP에서 바꿀 수 있게 둠
	static ConstructorHelpers::FObjectFinder<USoundBase> LookAroundSoundAsset(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPoliceVoiceLoop.SW_YKPoliceVoiceLoop"));
	static ConstructorHelpers::FObjectFinder<USoundBase> AttackHitSoundAsset(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPolicePunchHit.SW_YKPolicePunchHit"));
	static ConstructorHelpers::FObjectFinder<USoundAttenuation> PoliceAttenuationAsset(TEXT("/Game/AYoink/AI/Police/Audio/ATT_YKPoliceSound.ATT_YKPoliceSound"));
	LookAroundAudio->SetSound(LookAroundSoundAsset.Object);
	AttackHitSound = AttackHitSoundAsset.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> AttackGruntAsset(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPoliceAttackGrunt.SW_YKPoliceAttackGrunt"));
	AttackGruntSound = AttackGruntAsset.Object;
	PoliceSoundAttenuation = PoliceAttenuationAsset.Object;

	static ConstructorHelpers::FObjectFinder<USoundBase> SwingSound01(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPoliceSwing_01.SW_YKPoliceSwing_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SwingSound02(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPoliceSwing_02.SW_YKPoliceSwing_02"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SwingSound03(TEXT("/Game/AYoink/AI/Police/Audio/SW_YKPoliceSwing_03.SW_YKPoliceSwing_03"));
	AttackSwingSounds = { SwingSound01.Object, SwingSound02.Object, SwingSound03.Object };

	PatrolComponent = CreateDefaultSubobject<UYKAIPatrolComponent>(TEXT("PatrolComponent"));

	StatusEffectComponent = CreateDefaultSubobject<UYKStatusEffectComponent>(TEXT("StatusEffectComponent"));
	//시험용 값임. 플레이어와 같은 시간 동안 걸려 있음. 0.5일 때는 공중에 떠 있는 동안 풀렸음
	StatusEffectComponent->StatusDurationMultiplier = 1.0f;
	//물리로 쓰러지면 어색해서 래그돌 무기에 맞으면 피격 모션만 재생함
	StatusEffectComponent->bUseRagdollPhysics = false;

	//플레이어 근접 무기와 같은 판정 박스를 씀. 콜리전 설정은 컴포넌트가 맡음
	AttackHitCollision = CreateDefaultSubobject<UYKMeleeHitBoxComponent>(TEXT("AttackHitCollision"));
	AttackHitCollision->SetupAttachment(GetMesh(), TEXT("hand_l"));
	AttackHitCollision->SetBoxExtent(FVector(12.0f, 12.0f, 12.0f));

	//플레이어처럼 화면 없는 데디 서버에서도 뼈를 갱신해야 판정 박스가 주먹을 따라감
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	SightDecal = CreateRangeDecal(TEXT("SightDecal"));
	DistanceDecal = CreateRangeDecal(TEXT("DistanceDecal"));
	HearingDecal = CreateRangeDecal(TEXT("HearingDecal"));

	//대기·달리기·둘러보기 모션 선택은 메시의 AnimBP가 맡아서 Tick이 필요 없음
	PrimaryActorTick.bCanEverTick = false;

	//스포너로 만든 경찰도 AIController가 붙어야 움직임
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	//시험용 값임. 플레이어 걷기 600보다 빠르고 달리기 900보다 느림
	GetCharacterMovement()->MaxWalkSpeed = 750.0f;
}

void AYKAIPoliceCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKAIPoliceCharacter, bAttackAudioActive);
}

void AYKAIPoliceCharacter::SetAttackAudioActive(bool bActive)
{
	if (bAttackAudioActive == bActive)
	{
		return;
	}
	bAttackAudioActive = bActive;
	OnRep_AttackAudioActive();
}

void AYKAIPoliceCharacter::OnRep_AttackAudioActive()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (bAttackAudioActive)
	{
		LookAroundAudio->Stop();
	}
	else if (!LookAroundAudio->IsPlaying())
	{
		LookAroundAudio->SetAttenuationSettings(PoliceSoundAttenuation);
		LookAroundAudio->Play();
	}
}

void AYKAIPoliceCharacter::MC_PlayAttackHitSound_Implementation(FVector_NetQuantize Location)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	AttackSwingAudio->Stop();
	if (AttackHitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AttackHitSound, Location, 1.0f, 1.0f, 0.0f, PoliceSoundAttenuation);
	}
}

void AYKAIPoliceCharacter::BeginPlay()
{
	Super::BeginPlay();
	//소켓에 붙은 소품이 다른 캐릭터를 막거나 NavMesh를 깎지 않게 함
	TInlineComponentArray<UStaticMeshComponent*> PropMeshes;
	GetComponents(PropMeshes);
	for (UStaticMeshComponent* PropMesh : PropMeshes)
	{
		if (PropMesh->IsAttachedTo(GetMesh()))
		{
			PropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			PropMesh->SetCanEverAffectNavigation(false);
		}
	}
	OnRep_AttackAudioActive();

	//상태 변화 알림은 서버와 클라이언트 모두에서 와서 겉모습은 여기서 함께 처리함
	StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKAIPoliceCharacter::HandleStatusVisualChanged);

	if (HasAuthority())
	{
		StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKAIPoliceCharacter::HandleStatusChanged);
		//판정은 서버에서만 함
		AttackHitCollision->OnMeleeHit.AddUObject(this, &AYKAIPoliceCharacter::OnAttackHit);
	}

	//빛과 판정이 어긋나지 않게 밤 시야 값을 손전등에도 씀
	//손전등 빛은 BP에서 손전등 소품 아래에 단 SpotLight를 찾아 씀
	if (USpotLightComponent* Flashlight = FindComponentByClass<USpotLightComponent>())
	{
		Flashlight->SetAttenuationRadius(NightSightRadius);
		Flashlight->SetOuterConeAngle(NightSightAngle);
		Flashlight->SetInnerConeAngle(NightSightAngle * 0.8f);
	}

	//클라이언트에는 AIController가 없어서 기본 객체의 설정값을 읽음
	const AYKAIPoliceController* DefaultController = AIControllerClass ? Cast<AYKAIPoliceController>(AIControllerClass->GetDefaultObject()) : nullptr;
	const UAIPerceptionComponent* DefaultPerception = DefaultController ? DefaultController->GetAIPerceptionComponent() : nullptr;
	const UAISenseConfig_Hearing* HearingConfig = DefaultPerception ? DefaultPerception->GetSenseConfig<UAISenseConfig_Hearing>() : nullptr;
	if (bShowDetectionRange && DefaultController && HearingConfig)
	{
		DistanceDecal->SetVisibility(bShowDistanceDecal);
		HearingDecal->SetVisibility(bShowHearingDecal);
		SetRangeDecal(DistanceDecal, FLinearColor::Red, DefaultController->GetDetectionRadius(), 180.0f);
		SetRangeDecal(HearingDecal, FLinearColor::Green, HearingConfig->HearingRange, 180.0f);
	}
	ApplyDayNight();

	//페이즈 변경 델리게이트가 없어서 주기적으로 읽음
	UpdateDayNight();
	GetWorldTimerManager().SetTimer(DayNightTimer, this, &AYKAIPoliceCharacter::UpdateDayNight, 0.5f, true);
}

void AYKAIPoliceCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	ApplyDayNight();
}

void AYKAIPoliceCharacter::HandleStatusChanged(EYKStatusEffect NewStatus)
{
	if (NewStatus != EYKStatusEffect::None)
	{
		FinishItemPush();
	}

	AAIController* AIController = GetController<AAIController>();
	UBrainComponent* BrainComponent = AIController ? AIController->GetBrainComponent() : nullptr;
	if (!BrainComponent)
	{
		return;
	}

	if (NewStatus == EYKStatusEffect::None)
	{
		BrainComponent->ResumeLogic(TEXT("Status cleared"));
		return;
	}

	//휘두르던 중에 맞으면 남은 판정을 끊고, 풀린 뒤 공격 Task가 바로 끝나게 함
	EndAttackHit();
	AttackAnimationEndTime = 0.0f;

	//행동 트리가 멈추면 주변 살피기 Task가 끝을 알리지 못해서 여기서 꺼 둠
	SetLookingAround(false);

	AIController->StopMovement();
	BrainComponent->PauseLogic(TEXT("Status applied"));
}

void AYKAIPoliceCharacter::HandleStatusVisualChanged(EYKStatusEffect NewStatus)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	//이전 상태 겉모습을 먼저 끔
	StatusElectricity->Deactivate();
	StatusAudio->Stop();
	FrozenIce->SetHiddenInGame(true);

	//감전·빙결은 맞은 자세 그대로 멈춤
	GetMesh()->bPauseAnims = NewStatus == EYKStatusEffect::Shocked || NewStatus == EYKStatusEffect::Frozen;
	//감전 중에만 몸을 빛나게 함
	GetMesh()->SetOverlayMaterial(NewStatus == EYKStatusEffect::Shocked ? StunOverlayMaterial.Get() : nullptr);
	//기절·래그돌 중에만 머리 위 별을 띄우고 돌림
	const bool bDizzy = NewStatus == EYKStatusEffect::Stunned || NewStatus == EYKStatusEffect::Ragdoll;
	DizzyStars->SetHiddenInGame(!bDizzy, true);
	DizzyStarsRotation->SetActive(bDizzy);

	if (NewStatus == EYKStatusEffect::Shocked)
	{
		StatusElectricity->Activate(true);
		StatusAudio->SetSound(StunLoopSound);
		StatusAudio->Play();
	}
	else if (NewStatus == EYKStatusEffect::Dancing)
	{
		StatusAudio->SetSound(DanceMusic);
		StatusAudio->Play();
	}
	else if (NewStatus == EYKStatusEffect::Frozen && FrozenIce->GetStaticMesh())
	{
		//멈춘 자세의 몸 메시 범위를 캡슐 기준으로 읽어 팔 끝까지 덮게 얼음 크기를 맞춤
		const FBox Body = GetMesh()->CalcBounds(GetMesh()->GetRelativeTransform()).GetBox();
		const FVector BodySize = Body.GetSize();
		//방향을 돌려도 몸이 삐져나오지 않게 앞뒤·좌우 중 넓은 쪽으로 맞춤
		const float Horizontal = FMath::Max(BodySize.X, BodySize.Y);
		const FBoxSphereBounds MeshBounds = FrozenIce->GetStaticMesh()->GetBounds();
		const FVector MeshSize = (MeshBounds.BoxExtent * 2.0f).ComponentMax(FVector(KINDA_SMALL_NUMBER));
		const FVector Scale = FVector(Horizontal / MeshSize.X, Horizontal / MeshSize.Y, BodySize.Z / MeshSize.Z) * 1.35f;
		//기울이면 모서리가 몸 범위를 벗어나서 좌우 방향만 랜덤으로 돌림
		const FRotator Rotation(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
		FrozenIce->SetRelativeRotation(Rotation);
		FrozenIce->SetRelativeScale3D(Scale);
		FrozenIce->SetRelativeLocation(Body.GetCenter() - Rotation.RotateVector(MeshBounds.Origin * Scale));
		FrozenIce->SetHiddenInGame(false);
		UGameplayStatics::PlaySoundAtLocation(this, FrozenSound, GetActorLocation());
	}
}

void AYKAIPoliceCharacter::UpdateDayNight()
{
	const AYKStealGameState* StealGameState = GetWorld()->GetGameState<AYKStealGameState>();
	const EYKPhase Phase = StealGameState ? StealGameState->GetCurrentPhase() : EYKPhase::NotStarted;
	const bool bNight = bTestNight || Phase == EYKPhase::FirstNight || Phase == EYKPhase::SecondNight || Phase == EYKPhase::ThirdNight;
	if (bNight != bIsNight)
	{
		bIsNight = bNight;
		ApplyDayNight();
	}
}

void AYKAIPoliceCharacter::ApplyDayNight()
{
	//낮밤 페이즈가 확정되기 전까지 손전등은 끄지 않고 BP의 Visible 값대로 항상 켜 둠
	SightDecal->SetVisibility(bShowSightDecal && (bIsNight || bShowDetectionRange));
	SetRangeDecal(SightDecal, FLinearColor::Yellow, bIsNight ? NightSightRadius : DaySightRadius, bIsNight ? NightSightAngle : DaySightAngle);

	if (AYKAIPoliceController*PoliceController = GetController<AYKAIPoliceController>())
	{
		PoliceController->SetSight(bIsNight ? NightSightRadius : DaySightRadius, bIsNight ? NightSightAngle : DaySightAngle);
	}
}

UDecalComponent* AYKAIPoliceCharacter::CreateRangeDecal(FName Name)
{
	UDecalComponent* Decal = CreateDefaultSubobject<UDecalComponent>(Name);
	Decal->SetupAttachment(GetCapsuleComponent());
	//데칼은 X축 방향으로 투사돼서 아래를 보게 돌림
	Decal->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	Decal->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	Decal->SetVisibility(false);
	return Decal;
}

void AYKAIPoliceCharacter::SetRangeDecal(UDecalComponent* Decal, const FLinearColor& Color, float Radius, float HalfAngle) const
{
	if (!DetectionDecalMaterial || IsNetMode(NM_DedicatedServer))
	{
		return;
	}

	UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Decal->GetDecalMaterial());
	if (!Material)
	{
		Decal->SetDecalMaterial(DetectionDecalMaterial);
		Material = Decal->CreateDynamicMaterialInstance();
	}

	Material->SetVectorParameterValue(TEXT("Color"), Color);
	Material->SetScalarParameterValue(TEXT("HalfAngle"), HalfAngle);
	//투사 깊이가 깊으면 벽을 타고 올라가서 바닥 근처만 칠함
	Decal->DecalSize = FVector(60.0f, Radius, Radius);
	Decal->MarkRenderStateDirty();
}

void AYKAIPoliceCharacter::MC_PlayAttackMontage_Implementation(int32 SwingSoundIndex)
{
	//서버는 이 값으로 공격이 끝났는지 앎
	AttackAnimationEndTime = GetWorld()->GetTimeSeconds() + GetAttackLength();

	//AnimBP의 슬롯 위에 덮어 틂. PlayAnimation을 쓰면 AnimBP가 꺼져서 몽타주만 씀
	PlayAnimMontage(AttackMontage, AttackPlayRate);

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (AttackGruntSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, AttackGruntSound, GetActorLocation(), 1.0f, 1.0f, 0.0f, PoliceSoundAttenuation);
		}
		AttackSwingAudio->Stop();
		if (AttackSwingSounds.IsValidIndex(SwingSoundIndex) && AttackSwingSounds[SwingSoundIndex])
		{
			AttackSwingAudio->SetSound(AttackSwingSounds[SwingSoundIndex]);
			AttackSwingAudio->SetAttenuationSettings(PoliceSoundAttenuation);
			AttackSwingAudio->Play();
		}
	}
}

bool AYKAIPoliceCharacter::StartAttack(AActor* Target)
{
	const float AttackLength = GetAttackLength();
	if (!GetCharacterMovement()->IsMovingOnGround() || IsAttacking() || AttackLength <= 0.0f)
	{
		return false;
	}

	//물건을 밀던 중이면 밀기를 끊고 공격함. 밀기 중이라 공격이 실패하면 대상 앞에서 멈칫함
	FinishItemPush();

	SetAttackAudioActive(true);

	//데디 서버에서도 모션이 재생돼야 판정 박스가 손을 따라감
	MC_PlayAttackMontage(AttackSwingSounds.IsEmpty() ? INDEX_NONE : FMath::RandRange(0, AttackSwingSounds.Num() - 1));
	LungeToTarget(Target);

	//경찰은 컨트롤러 회전을 따라 돌아서 포커스를 걸면 대상 쪽을 봄. 이동 방향 포커스보다 우선함
	//공격이 끝날 때까지 계속 돌아서 판정 박스도 대상을 따라감
	if (AAIController* AIController = GetController<AAIController>())
	{
		AIController->SetFocus(Target, EAIFocusPriority::Gameplay);
	}

	//플레이어 근접 무기처럼 모션 시작부터 끝까지 판정을 켬. 켜는 순간 박스 안에 있는 대상도 바로 확인함
	AttackHitCollision->BeginHitTrace();
	GetWorldTimerManager().SetTimer(AttackHitTimer, this, &AYKAIPoliceCharacter::EndAttackHit, AttackLength, false);
	return true;
}

void AYKAIPoliceCharacter::LungeToTarget(const AActor* Target)
{
	//공격을 시작한 순간의 대상 위치로만 감. 그 사이 대시로 빠지면 피할 수 있음
	//몸이 겹치지 않게 두 캡슐 반지름만큼 앞에서 멈춤. 높이는 그대로 두고 바닥을 따라 감
	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.0f;
	const float StopDistance = GetCapsuleComponent()->GetScaledCapsuleRadius() + Target->GetSimpleCollisionRadius();
	const float LungeDistance = ToTarget.Size() - StopDistance;
	if (LungeDistance <= 0.0f)
	{
		return;
	}

	//루트 모션 소스는 캐릭터 무브먼트가 서버에서 움직이고 위치 복제로 클라이언트에 보여 줌
	const TSharedPtr<FRootMotionSource_MoveToForce> Lunge = MakeShared<FRootMotionSource_MoveToForce>();
	Lunge->InstanceName = LungeRootMotionName;
	Lunge->AccumulateMode = ERootMotionAccumulateMode::Override;
	Lunge->Duration = AttackLungeDuration;
	Lunge->StartLocation = GetActorLocation();
	Lunge->TargetLocation = GetActorLocation() + ToTarget.GetSafeNormal() * LungeDistance;
	//돌진이 끝나면 미끄러지지 않고 그 자리에 섬
	Lunge->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Lunge->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	GetCharacterMovement()->ApplyRootMotionSource(Lunge);
}

bool AYKAIPoliceCharacter::IsAttacking() const
{
	return GetWorld()->GetTimeSeconds() < AttackAnimationEndTime;
}

float AYKAIPoliceCharacter::GetAttackLength() const
{
	if (!AttackMontage)
	{
		return 0.0f;
	}

	const float AssetRate = FMath::IsNearlyZero(AttackMontage->RateScale) ? 1.0f : FMath::Abs(AttackMontage->RateScale);
	return AttackMontage->GetPlayLength() / (AssetRate * AttackPlayRate);
}

void AYKAIPoliceCharacter::EndAttackHit()
{
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	SetAttackAudioActive(false);
	AttackHitCollision->EndHitTrace();
	AttackHitActors.Reset();

	//스턴 등으로 끊기면 남은 돌진도 멈춤
	GetCharacterMovement()->RemoveRootMotionSource(LungeRootMotionName);

	//공격이 끝나거나 스턴 등으로 끊기면 대상 쪽으로 돌던 걸 멈춤
	if (AAIController* AIController = GetController<AAIController>())
	{
		AIController->ClearFocus(EAIFocusPriority::Gameplay);
	}
}

void AYKAIPoliceCharacter::OnAttackHit(AActor* OtherActor)
{
	//자기 자신과 다른 경찰은 때리지 않음. 캡슐과 메시가 따로 겹쳐도 한 번만 맞힘
	if (!OtherActor || OtherActor->IsA<AYKAIPoliceCharacter>() || AttackHitActors.Contains(OtherActor))
	{
		return;
	}

	UYKStatusEffectComponent* TargetStatus = OtherActor->FindComponentByClass<UYKStatusEffectComponent>();
	if (!TargetStatus)
	{
		return;
	}

	//벽 너머 대상은 맞지 않게 경찰과 대상 사이가 막혔는지 확인함
	FCollisionQueryParams SightParams;
	SightParams.AddIgnoredActor(this);
	SightParams.AddIgnoredActor(OtherActor);
	//양쪽 캐릭터가 들고 있는 아이템은 벽 검사에서 제외함
	TArray<AActor*> AttachedActors;
	GetAttachedActors(AttachedActors);
	OtherActor->GetAttachedActors(AttachedActors, false);
	SightParams.AddIgnoredActors(AttachedActors);
	if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), OtherActor->GetActorLocation(), ECC_Visibility, SightParams))
	{
		return;
	}

	AttackHitActors.Add(OtherActor);

	//서버에서 닿은 대상을 경찰에서 이어 보여 줌
	MC_DrawAttackDebug(GetActorLocation(), OtherActor->GetActorLocation());

	//근접 무기처럼 경찰이 보는 방향으로 날림
	TargetStatus->ApplyRagdoll(GetActorForwardVector(), AttackDamage);
	MC_PlayAttackHitSound(OtherActor->GetActorLocation());

	UE_LOG(LogTemp, Log, TEXT("[PoliceAttack][Server] %s hit %s."), *GetName(), *OtherActor->GetName());
}

void AYKAIPoliceCharacter::MC_DrawAttackDebug_Implementation(FVector Start, FVector End)
{
#if ENABLE_DRAW_DEBUG
	//무기 판정과 같이 yk.Weapon.Debug 1일 때만 그림
	static const IConsoleVariable* WeaponDebug = IConsoleManager::Get().FindConsoleVariable(TEXT("yk.Weapon.Debug"));
	if (WeaponDebug && WeaponDebug->GetInt() == 0)
	{
		return;
	}

	//무기 판정처럼 맞힌 선을 초록으로 2초 동안 보여 줌
	DrawDebugLine(GetWorld(), Start, End, FColor::Green, false, 2.0f, 0, 2.0f);
#endif
}
