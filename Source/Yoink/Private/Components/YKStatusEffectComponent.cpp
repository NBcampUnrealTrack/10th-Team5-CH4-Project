#include "Components/YKStatusEffectComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UYKStatusEffectComponent::UYKStatusEffectComponent()
{
	//쓰러져 있는 동안만 캡슐을 메시 위치로 옮기려고 Tick을 켬
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);

	//플레이어·경찰 BP마다 따로 넣지 않게 기본 표를 연결해 둠
	static ConstructorHelpers::FObjectFinder<UDataTable> TableFinder(
		TEXT("/Game/AYoink/Core/Data/DT_YKStatusEffect.DT_YKStatusEffect"));
	if (TableFinder.Succeeded())
	{
		StatusEffectTable = TableFinder.Object;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[StatusEffect] DT_YKStatusEffect could not be loaded."));
	}
}

void UYKStatusEffectComponent::ApplyStatus(EYKStatusEffect NewStatus)
{
	if (!GetOwner()->HasAuthority() || NewStatus == EYKStatusEffect::None || CurrentStatus != EYKStatusEffect::None)
	{
		return;
	}

	const FYKStatusEffectRow* Row = FindStatusRow(NewStatus);
	if (!Row)
	{
		return;
	}

	ApplyStatusFor(NewStatus, Row->Duration);
}

void UYKStatusEffectComponent::ApplyStatusFor(EYKStatusEffect NewStatus, float Duration)
{
	if (!GetOwner()->HasAuthority() || NewStatus == EYKStatusEffect::None || CurrentStatus != EYKStatusEffect::None || Duration <= 0.0f)
	{
		return;
	}

	CurrentStatus = NewStatus;
	HandleStatusChanged(EYKStatusEffect::None);
	GetWorld()->GetTimerManager().SetTimer(RecoverTimer, this, &UYKStatusEffectComponent::ClearStatus, Duration * StatusDurationMultiplier);
}

void UYKStatusEffectComponent::ApplyRagdoll(const FVector& HitDirection, float Damage)
{
	const FYKStatusEffectRow* Row = FindStatusRow(EYKStatusEffect::Ragdoll);
	if (!Row)
	{
		return;
	}

	//물리 대신 피격 모션을 쓰는 대상(경찰)은 공격력에 비례해 오래 묶임. 공격력 10(빠따)이 표의 시간임
	if (!bUseRagdollPhysics)
	{
		ApplyStatusFor(EYKStatusEffect::Ragdoll, Row->Duration * Damage / 10.0f);
		return;
	}

	const float LaunchSpeed = Damage * Row->LaunchSpeedPerDamage;
	RagdollVelocity = HitDirection.GetSafeNormal2D() * LaunchSpeed + FVector::UpVector * LaunchSpeed * Row->LaunchUpRatio;
	ApplyStatus(EYKStatusEffect::Ragdoll);
}

const FYKStatusEffectRow* UYKStatusEffectComponent::FindStatusRow(EYKStatusEffect Status) const
{
	if (!StatusEffectTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("[StatusEffect] %s has no StatusEffectTable."), *GetNameSafe(GetOwner()));
		return nullptr;
	}

	//행 이름을 enum 이름과 맞춰 두어 상태를 추가해도 코드 수정 없이 행만 넣으면 됨
	const FName RowName(StaticEnum<EYKStatusEffect>()->GetNameStringByValue(static_cast<int64>(Status)));
	return StatusEffectTable->FindRow<FYKStatusEffectRow>(RowName, TEXT("StatusEffect"));
}

void UYKStatusEffectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	//카메라와 경찰 추적이 캡슐 기준이라 날아가는 메시를 따라가게 함
	const ACharacter* Character = GetOwner<ACharacter>();
	if (Character)
	{
		//래그돌 중 메시 위치는 골반 몸을 따라가서 바닥보다 높음. 그대로 쓰면 일어날 때 공중에서 떨어짐
		//메시 아래로 바닥을 찾아 캡슐을 바닥 위에 세움. 바닥이 없으면 공중이라 메시 위치를 그대로 씀
		const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector MeshLocation = Character->GetMesh()->GetComponentLocation();
		FCollisionQueryParams FloorParams;
		FloorParams.AddIgnoredActor(GetOwner());
		FHitResult FloorHit;
		const bool bFoundFloor = GetWorld()->LineTraceSingleByChannel(FloorHit, MeshLocation, MeshLocation - FVector::UpVector * HalfHeight * 2.0f, ECC_Visibility, FloorParams);
		const FVector CapsuleLocation = (bFoundFloor ? FloorHit.Location : MeshLocation) + FVector::UpVector * HalfHeight;
		//벽 안으로 들어가지 않게 충돌을 검사하며 옮김
		FHitResult SweepHit;
		GetOwner()->SetActorLocation(CapsuleLocation, true, &SweepHit);

		//창틀 같은 모서리에 걸리면 계속 막혀서 캡슐이 맞은 자리에 남음. 메시 근처의 빈 자리를 찾아 바로 옮김
		FVector FreeLocation = CapsuleLocation;
		if (SweepHit.bBlockingHit && GetWorld()->FindTeleportSpot(GetOwner(), FreeLocation, GetOwner()->GetActorRotation()))
		{
			GetOwner()->SetActorLocation(FreeLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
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

	if (PreviousStatus == EYKStatusEffect::Ragdoll && bUseRagdollPhysics)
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

	if (CurrentStatus == EYKStatusEffect::Ragdoll && bUseRagdollPhysics)
	{
		EnterRagdoll();
	}

	RefreshStatusParticle();
	RefreshStatusMontage(Character);

	OnStatusChanged.Broadcast(CurrentStatus);
}

void UYKStatusEffectComponent::RefreshStatusMontage(ACharacter* Character)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		ActiveStatusMontage = nullptr;
		return;
	}

	if (ActiveStatusMontage)
	{
		AnimInstance->Montage_Stop(0.1f, ActiveStatusMontage);
		ActiveStatusMontage = nullptr;
	}

	//물리 래그돌은 모션 대신 몸이 쓰러져서 재생하지 않음
	if (CurrentStatus == EYKStatusEffect::None || (CurrentStatus == EYKStatusEffect::Ragdoll && bUseRagdollPhysics))
	{
		return;
	}

	const TObjectPtr<UAnimMontage>* Montage = StatusMontages.Find(CurrentStatus);
	if (!Montage || !*Montage || AnimInstance->Montage_Play(*Montage) <= 0.0f)
	{
		return;
	}

	ActiveStatusMontage = *Montage;
	if (CurrentStatus == EYKStatusEffect::Dancing || CurrentStatus == EYKStatusEffect::Ragdoll)
	{
		//춤은 상태가 풀릴 때까지 첫 섹션을 반복함
		//래그돌 모션(경찰)은 맞는 섹션 뒤 비틀거리는 마지막 섹션을 반복함. 춤은 섹션이 하나라 마지막이 첫 섹션임
		const FName Section = ActiveStatusMontage->GetSectionName(ActiveStatusMontage->GetNumSections() - 1);
		if (Section != NAME_None)
		{
			AnimInstance->Montage_SetNextSection(Section, Section, ActiveStatusMontage);
		}
	}
}

void UYKStatusEffectComponent::RefreshStatusParticle()
{
	//이전 상태 파티클은 남은 입자가 자연스럽게 사라지게 끄기만 함. 다 사라지면 자동으로 지워짐
	if (StatusParticle)
	{
		StatusParticle->Deactivate();
		StatusParticle = nullptr;
	}

	//데디 서버는 화면이 없어서 띄우지 않음. 회복 상태(None)는 표에 행이 없어서 찾지 않음
	if (GetNetMode() == NM_DedicatedServer || CurrentStatus == EYKStatusEffect::None)
	{
		return;
	}

	const FYKStatusEffectRow* Row = FindStatusRow(CurrentStatus);
	//감전은 표에 행이 없으면 기절 파티클을 같이 씀
	if (!Row && CurrentStatus == EYKStatusEffect::Shocked)
	{
		Row = FindStatusRow(EYKStatusEffect::Stunned);
	}
	if (!Row || !Row->Particle)
	{
		return;
	}

	//캡슐 꼭대기에 붙임. 래그돌 중에도 캡슐이 메시를 따라가서 같이 움직임
	const ACharacter* Character = GetOwner<ACharacter>();
	const FVector HeadOffset = FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	StatusParticle = UNiagaraFunctionLibrary::SpawnSystemAttached(Row->Particle, Character->GetRootComponent(), NAME_None,
		HeadOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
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
	//손전등·곤봉처럼 메시에 붙은 부품이 래그돌 몸과 겹쳐 있으면 서로 밀어내서 속도가 0이어도 날아감
	//같은 액터의 부품은 래그돌 몸을 무시하게 함. 남이 든 아이템은 건드리지 않음
	TArray<USceneComponent*> AttachedChildren;
	Mesh->GetChildrenComponents(true, AttachedChildren);
	for (USceneComponent* Child : AttachedChildren)
	{
		UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Child);
		if (Primitive && Primitive->GetOwner() == Character)
		{
			Primitive->SetCollisionResponseToChannel(Mesh->GetCollisionObjectType(), ECR_Ignore);
		}
	}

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
