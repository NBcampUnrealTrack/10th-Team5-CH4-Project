#include "AI/Police/YKAIPoliceCharacter.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "AI/Police/YKAIPoliceController.h"
#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AYKAIPoliceCharacter::AYKAIPoliceCharacter()
{
	PatrolComponent = CreateDefaultSubobject<UYKAIPatrolComponent>(TEXT("PatrolComponent"));

	StatusEffectComponent = CreateDefaultSubobject<UYKStatusEffectComponent>(TEXT("StatusEffectComponent"));
	//시험용 값임. 플레이어보다 절반 빨리 풀림
	StatusEffectComponent->StatusDurationMultiplier = 0.5f;

	SightDecal = CreateRangeDecal(TEXT("SightDecal"));
	DistanceDecal = CreateRangeDecal(TEXT("DistanceDecal"));
	HearingDecal = CreateRangeDecal(TEXT("HearingDecal"));

	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnimationAsset(TEXT("/Game/Marketplace/Creative_Characters_FREE/Animations/ANIM_Idle_Look_Around.ANIM_Idle_Look_Around"));
	IdleAnimation = IdleAnimationAsset.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnimationAsset(TEXT("/Game/Marketplace/Creative_Characters_FREE/Animations/ANIM_Run_Forward.ANIM_Run_Forward"));
	RunAnimation = RunAnimationAsset.Object;

	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnimationAsset(TEXT("/Game/Marketplace/Creative_Characters_FREE/Animations/ANIM_Jump_Start.ANIM_Jump_Start"));
	AttackAnimation = AttackAnimationAsset.Object;

	//스포너로 만든 경찰도 AIController가 붙어야 움직임
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	//시험용 값임. 플레이어 걷기 600보다 빠르고 달리기 900보다 느림
	GetCharacterMovement()->MaxWalkSpeed = 750.0f;
}

void AYKAIPoliceCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKAIPoliceCharacter::HandleStatusChanged);
	}

	//데디 서버는 화면이 없어서 애니메이션을 고를 필요가 없음
	SetActorTickEnabled(!IsNetMode(NM_DedicatedServer));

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

	AIController->StopMovement();
	BrainComponent->PauseLogic(TEXT("Status applied"));
}

void AYKAIPoliceCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetWorld()->GetTimeSeconds() < AttackAnimationEndTime)
	{
		return;
	}

	UAnimSequence* NextAnimation = GetVelocity().SizeSquared2D() > 100.0f ? RunAnimation : IdleAnimation;
	if (NextAnimation && NextAnimation != CurrentAnimation)
	{
		CurrentAnimation = NextAnimation;
		GetMesh()->PlayAnimation(NextAnimation, true);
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

void AYKAIPoliceCharacter::MC_PlayAttackMontage_Implementation()
{
	if (AttackMontage)
	{
		PlayAnimMontage(AttackMontage);
		return;
	}

	if (AttackAnimation)
	{
		CurrentAnimation = AttackAnimation;
		AttackAnimationEndTime = GetWorld()->GetTimeSeconds() + AttackAnimation->GetPlayLength();
		GetMesh()->PlayAnimation(AttackAnimation, false);
	}
}
