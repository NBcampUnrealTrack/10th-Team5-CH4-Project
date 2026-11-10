#include "Characters/YKPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/YKCarryComponent.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "Item/YKMeleeWeapon.h"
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
#include "Components/YKStatusEffectComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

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
		StopMeleeHitWindow();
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

	const bool bDropping = CarryComponent->IsCarrying();
	AYKBaseItem* Item = bDropping ? CarryComponent->GetCarriedItem() : CarryComponent->FindPickupCandidate();
	const FName CarrySocket = CarryComponent->GetCarrySocketName(Item);
	if (!bDropping && Item && !CarryComponent->HasCarrySocket(CarrySocket))
	{
		const FString Message = FString::Printf(TEXT("[ItemInteract][Server] Missing %s on %s."), *CarrySocket.ToString(), *GetName());
		UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
		ClientShowInteractLog(Message, FColor::Red);
#endif
		return;
	}

	const FString ItemName = GetNameSafe(Item);
	const bool bSuccess = bDropping ? CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Place) : CarryComponent->TryCarry(Item);
	const FString Message = FString::Printf(TEXT("[ItemInteract][Server] Carrier=%s %s=%s Socket=%s Result=%s"),
		*GetName(), bDropping ? TEXT("Drop") : TEXT("Pickup"), *ItemName, *CarrySocket.ToString(),
		bSuccess ? TEXT("OK") : TEXT("Skipped"));
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	ClientShowInteractLog(Message, bSuccess ? FColor::Green : FColor::Yellow);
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

	AYKBaseItem* Candidate = !CarryComponent->IsCarrying() && StatusEffectComponent->GetCurrentStatus() == EYKStatusEffect::None
		? CarryComponent->FindPickupCandidate() : nullptr;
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
	InteractLogLines.Add(FInteractLogLine{Message, Color});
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

	float Y = 48.f;
	for (const FInteractLogLine& Line : InteractLogLines)
	{
		Canvas->K2_DrawText(GEngine->GetSmallFont(), Line.Message, FVector2D(16.f, Y),
			FVector2D::UnitVector, FLinearColor(Line.Color));
		Y += 20.f;
	}
}

void AYKPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//들고 있던 아이템 정리는 운반 컴포넌트의 EndPlay에서 처리함
	GetWorldTimerManager().ClearTimer(InteractRangeTimer);
	StopMeleeHitWindow();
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

	const float DurabilityBefore = Weapon->GetCurrentDurability();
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
		Melee->Attack();
		MC_PlayCombatAnimation(Clip, Rate);

		//타격 구간이 시작되면 끝날 때까지 일정 간격으로 전방을 반복해서 판정함
		const bool bSlash = Clip == SwordSlashAnimation;
		const float HitStart = bSlash ? SwordSlashHitStartFraction : SwordAttackHitStartFraction;
		const float HitEnd = FMath::Max(HitStart, bSlash ? SwordSlashHitEndFraction : SwordAttackHitEndFraction);
		StopMeleeHitWindow();
		SwingingMeleeWeapon = Melee;
		MeleeHitWindowEndTime = Now + Duration * HitEnd;
		GetWorldTimerManager().SetTimer(MeleeHitTimer, this, &AYKPlayerCharacter::CheckMeleeHit,
			FMath::Max(0.01f, MeleeHitCheckInterval), true, Duration * HitStart);
	}
	else
	{
		Weapon->Attack();
	}
	UE_LOG(LogTemp, Log, TEXT("[Attack][Server] Weapon=%s Durability=%.1f -> %.1f"),
		*GetNameSafe(Weapon), DurabilityBefore, Weapon->GetCurrentDurability());
}

void AYKPlayerCharacter::CheckMeleeHit()
{
	//공격자가 쓰러졌거나 무기를 놓았으면 남은 타격 구간을 취소함
	AYKMeleeWeapon* Weapon = SwingingMeleeWeapon.Get();
	if (GetWorld()->GetTimeSeconds() > MeleeHitWindowEndTime ||
		!Controller || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None ||
		!Weapon || Weapon != GetCarriedItem() || Weapon->ItemState != EYKItemState::Carried)
	{
		StopMeleeHitWindow();
		return;
	}

	//이미 맞은 대상은 통과하고, 먼저 막는 벽이나 다른 물체 뒤까지는 맞히지 않음
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * Weapon->GetAttackRange();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerMeleeHit), false, this);
	Params.AddIgnoredActor(Weapon);
	for (const TWeakObjectPtr<AActor>& HitActor : MeleeHitActors)
	{
		if (AActor* Actor = HitActor.Get())
		{
			Params.AddIgnoredActor(Actor);
		}
	}
	FHitResult Hit;
	GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(Weapon->GetAttackRadius()), Params);

	//맞지 않는 상태의 대상도 목록에 넣어 그 뒤의 대상을 가리지 않게 함
	AYKPlayerCharacter* Target = Cast<AYKPlayerCharacter>(Hit.GetActor());
	if (!Target)
	{
		return;
	}
	MeleeHitActors.Add(Target);
	if (!Target->ReceiveMeleeHit())
	{
		return;
	}

	const FString Message = FString::Printf(TEXT("[MeleeHit][Server] %s -> %s (%s)"),
		*GetName(), *Target->GetName(), *Weapon->GetName());
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	ClientShowInteractLog(Message, FColor::Green);
#endif
}

void AYKPlayerCharacter::StopMeleeHitWindow()
{
	GetWorldTimerManager().ClearTimer(MeleeHitTimer);
	SwingingMeleeWeapon.Reset();
	MeleeHitActors.Reset();
}

bool AYKPlayerCharacter::ReceiveMeleeHit()
{
	if (!HasAuthority() || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return false;
	}

	//피격 모션이 공격 모션을 끊으므로 아직 남은 내 타격 구간도 취소함
	StopMeleeHitWindow();
	if (LightHitAnimation)
	{
		MC_PlayCombatAnimation(LightHitAnimation, 1.f);
	}
	return true;
}

void AYKPlayerCharacter::MC_PlayCombatAnimation_Implementation(UAnimSequence* Animation, float PlayRate)
{
	if (GetNetMode() == NM_DedicatedServer || !Animation)
	{
		return;
	}

	//공격과 피격은 같은 슬롯을 사용해 가장 최근 동작으로 전환함
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, TEXT("DefaultSlot"), 0.05f, 0.08f, PlayRate);
	}
}
