#include "AI/Police/YKAIPoliceCharacter.h"

#include "AI/Base/YKAIPatrolComponent.h"
#include "AI/Police/YKAIPoliceController.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/YKMeleeHitBoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Components/DecalComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

//공격 돌진 루트 모션 이름임. 스턴 등으로 끊길 때 이 이름으로 찾아서 지움
static const TCHAR* const LungeRootMotionName = TEXT("PoliceLunge");

AYKAIPoliceCharacter::AYKAIPoliceCharacter()
{
	PatrolComponent = CreateDefaultSubobject<UYKAIPatrolComponent>(TEXT("PatrolComponent"));

	StatusEffectComponent = CreateDefaultSubobject<UYKStatusEffectComponent>(TEXT("StatusEffectComponent"));
	//시험용 값임. 플레이어보다 절반 빨리 풀림
	StatusEffectComponent->StatusDurationMultiplier = 0.5f;

	//플레이어 근접 무기와 같은 판정 박스를 씀. 콜리전 설정은 컴포넌트가 맡음
	AttackHitCollision = CreateDefaultSubobject<UYKMeleeHitBoxComponent>(TEXT("AttackHitCollision"));
	AttackHitCollision->SetupAttachment(GetMesh(), TEXT("LeftHand"));
	AttackHitCollision->SetBoxExtent(FVector(12.0f, 12.0f, 12.0f));

	//플레이어처럼 화면 없는 데디 서버에서도 뼈를 갱신해야 판정 박스가 주먹을 따라감
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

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
		//판정은 서버에서만 함
		AttackHitCollision->OnMeleeHit.AddUObject(this, &AYKAIPoliceCharacter::OnAttackHit);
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

	//휘두르던 중에 맞으면 남은 판정을 끊고, 풀린 뒤 공격 Task가 바로 끝나게 함
	EndAttackHit();
	AttackAnimationEndTime = 0.0f;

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
	//공격 중엔 위에서 이미 빠져서 공격 모션이 먼저임. 움직이기 시작하면 달리기가 먼저임
	if (NextAnimation == IdleAnimation && IsLookingAround() && LookAroundAnimation)
	{
		NextAnimation = LookAroundAnimation;
	}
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
	//서버는 이 값으로 공격이 끝났는지 알고, 클라이언트는 대기·달리기로 덮어쓰지 않게 씀
	AttackAnimationEndTime = GetWorld()->GetTimeSeconds() + GetAttackLength();

	if (AttackMontage)
	{
		PlayAnimMontage(AttackMontage, AttackPlayRate);
		return;
	}

	if (AttackAnimation)
	{
		CurrentAnimation = AttackAnimation;
		GetMesh()->PlayAnimation(AttackAnimation, false);
		//대기·달리기는 PlayAnimation이 속도를 1로 되돌려서 공격에만 적용됨
		GetMesh()->SetPlayRate(AttackPlayRate);
	}
}

bool AYKAIPoliceCharacter::StartAttack(AActor* Target)
{
	const float AttackLength = GetAttackLength();
	if (IsAttacking() || AttackLength <= 0.0f)
	{
		return false;
	}

	//데디 서버에서도 모션이 재생돼야 판정 박스가 손을 따라감
	MC_PlayAttackMontage();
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
	const UAnimSequenceBase* Animation = AttackMontage ? static_cast<const UAnimSequenceBase*>(AttackMontage.Get()) : AttackAnimation.Get();
	if (!Animation)
	{
		return 0.0f;
	}

	const float AssetRate = FMath::IsNearlyZero(Animation->RateScale) ? 1.0f : FMath::Abs(Animation->RateScale);
	return Animation->GetPlayLength() / (AssetRate * AttackPlayRate);
}

void AYKAIPoliceCharacter::EndAttackHit()
{
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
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
	if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), OtherActor->GetActorLocation(), ECC_Visibility, SightParams))
	{
		return;
	}

	AttackHitActors.Add(OtherActor);

	//서버에서 닿은 대상을 경찰에서 이어 보여 줌
	MC_DrawAttackDebug(GetActorLocation(), OtherActor->GetActorLocation());

	//근접 무기처럼 경찰이 보는 방향으로 날림
	TargetStatus->ApplyRagdoll(GetActorForwardVector(), AttackDamage);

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
