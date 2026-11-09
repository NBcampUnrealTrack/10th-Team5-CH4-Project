#include "Components/YKStatusEffectComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UYKStatusEffectComponent::UYKStatusEffectComponent()
{
	//쓰러져 있는 동안만 캡슐을 메시 위치로 옮기려고 Tick을 켬
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UYKStatusEffectComponent::ApplyStatus(EYKStatusEffect NewStatus, float Duration)
{
	if (!GetOwner()->HasAuthority() || NewStatus == EYKStatusEffect::None || CurrentStatus != EYKStatusEffect::None)
	{
		return;
	}

	CurrentStatus = NewStatus;
	HandleStatusChanged(EYKStatusEffect::None);
	GetWorld()->GetTimerManager().SetTimer(RecoverTimer, this, &UYKStatusEffectComponent::ClearStatus, Duration * StatusDurationMultiplier);
}

void UYKStatusEffectComponent::ApplyRagdoll(const FVector& HitDirection, float Damage)
{
	const float LaunchSpeed = Damage * LaunchSpeedPerDamage;
	RagdollVelocity = HitDirection.GetSafeNormal2D() * LaunchSpeed + FVector::UpVector * LaunchSpeed * LaunchUpRatio;
	ApplyStatus(EYKStatusEffect::Ragdoll, RagdollRecoverTime);
}

void UYKStatusEffectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	//카메라와 경찰 추적이 캡슐 기준이라 날아가는 메시를 따라가게 함
	const ACharacter* Character = GetOwner<ACharacter>();
	if (Character)
	{
		const FVector CapsuleLocation = Character->GetMesh()->GetComponentLocation() + FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		//벽 안으로 들어가지 않게 충돌을 검사하며 옮김
		GetOwner()->SetActorLocation(CapsuleLocation, true);
	}
}

void UYKStatusEffectComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UYKStatusEffectComponent, RagdollVelocity);
	DOREPLIFETIME(UYKStatusEffectComponent, CurrentStatus);
}

void UYKStatusEffectComponent::OnRep_CurrentStatus(EYKStatusEffect PreviousStatus)
{
	HandleStatusChanged(PreviousStatus);
}

void UYKStatusEffectComponent::HandleStatusChanged(EYKStatusEffect PreviousStatus)
{
	ACharacter* Character = GetOwner<ACharacter>();
	if (!Character)
	{
		return;
	}

	if (PreviousStatus == EYKStatusEffect::Ragdoll)
	{
		ExitRagdoll();
	}

	//이동 모드를 끄면 이동·점프 입력이 함께 막힘
	if (CurrentStatus == EYKStatusEffect::None)
	{
		Character->GetCharacterMovement()->SetDefaultMovementMode();
	}
	else
	{
		Character->GetCharacterMovement()->DisableMovement();
	}

	if (CurrentStatus == EYKStatusEffect::Ragdoll)
	{
		EnterRagdoll();
	}

	OnStatusChanged.Broadcast(CurrentStatus);
}

void UYKStatusEffectComponent::EnterRagdoll()
{
	const ACharacter* Character = GetOwner<ACharacter>();
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	if (!Mesh->GetPhysicsAsset())
	{
		UE_LOG(LogTemp, Warning, TEXT("[StatusEffect] %s mesh needs a Physics Asset."), *Character->GetName());
	}

	MeshCollisionProfile = Mesh->GetCollisionProfileName();
	Mesh->SetCollisionProfileName(TEXT("Ragdoll"));
	//캡슐을 옮겨도 메시가 끌려가지 않게 분리함
	Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Mesh->SetSimulatePhysics(true);
	Mesh->SetAllPhysicsLinearVelocity(RagdollVelocity);
	SetComponentTickEnabled(true);
}

void UYKStatusEffectComponent::ExitRagdoll()
{
	SetComponentTickEnabled(false);

	ACharacter* Character = GetOwner<ACharacter>();
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionProfileName(MeshCollisionProfile);
	Mesh->AttachToComponent(Capsule, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Mesh->SetRelativeLocationAndRotation(Character->GetBaseTranslationOffset(), Character->GetBaseRotationOffset());
}

void UYKStatusEffectComponent::ClearStatus()
{
	const EYKStatusEffect PreviousStatus = CurrentStatus;
	CurrentStatus = EYKStatusEffect::None;
	HandleStatusChanged(PreviousStatus);
}
