#include "Characters/YKPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/YKCarryComponent.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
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
	Weapon->Attack();
	UE_LOG(LogTemp, Log, TEXT("[Attack][Server] Weapon=%s Durability=%.1f -> %.1f"),
		*GetNameSafe(Weapon), DurabilityBefore, Weapon->GetCurrentDurability());
}
