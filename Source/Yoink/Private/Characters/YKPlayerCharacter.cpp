#include "Characters/YKPlayerCharacter.h"
#include "Characters/YKPlayerController.h"

#include "Camera/CameraComponent.h"
#include "Core/YKPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Components/YKCarryComponent.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "Item/YKMeleeWeapon.h"
#include "Item/YKRangedWeapon.h"
#include "Item/Steal/YKMimicItem.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Components/YKOcclusionComponent.h"
#include "Components/YKSoundComponent.h"
#include "Components/YKStaminaComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/YKStatusEffectComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/YKTestStatusComponent.h" //[테스트 UI] 제거 시 삭제

namespace
{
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
	const float HeldSeconds = PlayerController ? PlayerController->GetInteractTapSeconds() : 0.0f;

	//주울 수 있는 아이템이 있으면 줍기를 먼저 함. 결과는 HandlePickupFinished에서 기록함
	AYKBaseItem* Candidate = CarryComponent->FindPickupCandidate();
	if (Candidate && CarryComponent->CanCarry(Candidate))
	{
		//자기 팀이 놓은 미믹은 들 수 없음
		const AYKMimicItem* Mimic = Cast<AYKMimicItem>(Candidate);
		if (Mimic && !Mimic->CanBeCarriedBy(this))
		{
			ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] %s cannot carry own team mimic."), *GetName()), false);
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

	AYKBaseItem* Item = CarryComponent->GetCarriedItem();
	const FName CarrySocket = CarryComponent->GetCarrySocketName(Item);
	const bool bSuccess = CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Place);
	ReportInteractResult(FString::Printf(TEXT("[ItemInteract][Server] Carrier=%s Drop=%s Socket=%s Result=%s"),
		*GetName(), *GetNameSafe(Item), *CarrySocket.ToString(), bSuccess ? TEXT("OK") : TEXT("Skipped")), bSuccess);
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

void AYKPlayerCharacter::CTS_PlaceMimic_Implementation()
{
	if (!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return;
	}

	FString FailReason;
	const AYKMimicItem* Mimic = AYKMimicItem::TryPlace(MimicClass, this, FailReason);
	const FString Message = FString::Printf(TEXT("[Mimic][Server] Placer=%s Result=%s"), *GetName(), Mimic ? TEXT("OK") : *FailReason);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	ClientShowInteractLog(Message, Mimic ? FColor::Green : FColor::Yellow);
#endif
}

void AYKPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	if (IsLocallyControlled())
	{
		GetWorldTimerManager().SetTimer(InteractRangeTimer, this, &AYKPlayerCharacter::UpdateInteractRangeLog, 0.1f, true);
	}
#endif
}

void AYKPlayerCharacter::UpdateInteractRangeLog()
{
	if (!IsLocallyControlled())
	{
		GetWorldTimerManager().ClearTimer(InteractRangeTimer);
		LastRangeCandidate.Reset();
		return;
	}

	AYKBaseItem* Candidate = StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None
		? CarryComponent->FindPickupCandidate() : nullptr;
	if (!CarryComponent->CanCarry(Candidate))
	{
		Candidate = nullptr;
	}
	if (Candidate != LastRangeCandidate.Get() && Candidate)
	{
		const FString Message = FString::Printf(TEXT("[ItemInteract][Local] In range: %s"), *Candidate->GetName());
		UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
		AppendInteractLog(Message, FColor::Cyan);
	}
	LastRangeCandidate = Candidate;
}

void AYKPlayerCharacter::ClientShowInteractLog_Implementation(const FString& Message, FColor Color)
{
	AppendInteractLog(Message, Color);
}

void AYKPlayerCharacter::AppendInteractLog(const FString& Message, FColor Color)
{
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
	//들고 있던 아이템 정리는 운반 컴포넌트의 EndPlay에서 처리함
	GetWorldTimerManager().ClearTimer(InteractRangeTimer);
	GetWorldTimerManager().ClearTimer(RangedFireTimer);
	StatusEffectComponent->OnStatusChanged.RemoveDynamic(this, &AYKPlayerCharacter::HandleRangedAttackStatusChanged);
	AHUD::OnHUDPostRender.Remove(InteractLogDrawHandle);
	Super::EndPlay(EndPlayReason);
}

void AYKPlayerCharacter::RequestAttack()
{
	if (IsLocallyControlled())
	{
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
		UE_LOG(LogTemp, Log, TEXT("[Attack][Server] %s attacked (request only)."), *GetName());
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
		UAnimSequence* Clip = SwordAttackAnimation;
		if (SwordSlashAnimation && (!Clip || FMath::RandBool()))
		{
			Clip = SwordSlashAnimation;
		}
		if (!Clip)
		{
			return;
		}
		//동적 몽타주의 실제 길이에는 시퀀스 자체의 RateScale도 반영됨
		const float Rate = FMath::Max(0.1f, MeleePlayRate);
		const float AssetRate = FMath::IsNearlyZero(Clip->RateScale) ? 1.f : FMath::Abs(Clip->RateScale);
		const float Duration = Clip->GetPlayLength() / (AssetRate * Rate);
		NextMeleeAttackTime = Now + FMath::Max(Duration * MeleeChainStartFraction, Melee->GetAttackInterval());
		MC_PlayCombatAnimation(Clip, Rate);

		//한 번의 휘두르기에 한 번만 호출한다. 명중 판정과 내구도 소모는 무기가 처리함
		//판정은 모션 시작부터 끝까지 켜서 위에서 모션을 튼 바로 뒤에 요청함
		Melee->Attack();
	}
	else
	{
		StartRangedAttack(Weapon);
	}
}

void AYKPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		StatusEffectComponent->OnStatusChanged.AddDynamic(this, &AYKPlayerCharacter::HandleRangedAttackStatusChanged);
		CarryComponent->OnPickupFinished.AddUObject(this, &AYKPlayerCharacter::HandlePickupFinished);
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

void AYKPlayerCharacter::HandleRangedAttackStatusChanged(EYKStatusEffect NewStatus)
{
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

void AYKPlayerCharacter::MC_PlayCombatAnimation_Implementation(UAnimSequence* Animation, float PlayRate)
{
	//무기 콜리전이 칼 위치를 따라가야 해서 데디 서버에서도 재생함
	if (!Animation)
	{
		return;
	}

	//서버가 고른 공격 클립을 상체 슬롯에서 재생함
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, TEXT("DefaultSlot"), 0.05f, 0.08f, PlayRate);
	}
}
