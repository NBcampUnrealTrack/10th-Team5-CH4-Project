#include "Components/YKStatusEffectComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsAsset.h"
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

	CurrentStatus = NewStatus;
	HandleStatusChanged(EYKStatusEffect::None);
	GetWorld()->GetTimerManager().SetTimer(RecoverTimer, this, &UYKStatusEffectComponent::ClearStatus, Row->Duration * StatusDurationMultiplier);
}

void UYKStatusEffectComponent::ApplyRagdoll(const FVector& HitDirection, float Damage)
{
	const FYKStatusEffectRow* Row = FindStatusRow(EYKStatusEffect::Ragdoll);
	if (!Row)
	{
		return;
	}

	//날아가지 않는 대상은 시작 속도를 0으로 둬서 그 자리에서 쓰러짐
	const float LaunchSpeed = bCanBeLaunched ? Damage * Row->LaunchSpeedPerDamage : 0.0f;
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
		const FVector CapsuleLocation = Character->GetMesh()->GetComponentLocation() + FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		//벽 안으로 들어가지 않게 충돌을 검사하며 옮김
		FHitResult SweepHit;
		GetOwner()->SetActorLocation(CapsuleLocation, true, &SweepHit);

		//창틀 같은 모서리에 걸리면 계속 막혀서 캡슐이 맞은 자리에 남음. 메시 근처의 빈 자리를 찾아 바로 옮김
		FVector FreeLocation = CapsuleLocation;
		if (SweepHit.bBlockingHit && GetWorld()->FindTeleportSpot(GetOwner(), FreeLocation, GetOwner()->GetActorRotation()))
		{
			GetOwner()->SetActorLocation(FreeLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}

		//확인용 로그임. 제자리 래그돌이 위로 뜨는 원인을 찾은 뒤 지움. 10프레임마다 위치·속도와 몸을 막고 있는 대상을 남김
		if (GFrameCounter % 10 == 0)
		{
			USkeletalMeshComponent* Mesh = Character->GetMesh();
			UE_LOG(LogTemp, Log, TEXT("[Ragdoll][Tick] %s Authority=%d Mesh=%s Velocity=%s Capsule=%s SweepBlock=%s"),
				*Character->GetName(), Character->HasAuthority() ? 1 : 0, *Mesh->GetComponentLocation().ToString(),
				*Mesh->GetPhysicsLinearVelocity().ToString(), *Character->GetActorLocation().ToString(),
				SweepHit.bBlockingHit ? *GetNameSafe(SweepHit.GetComponent()) : TEXT("none"));

			TArray<FOverlapResult> Overlaps;
			GetWorld()->ComponentOverlapMulti(Overlaps, Mesh, Mesh->GetComponentLocation(), Mesh->GetComponentQuat());
			for (const FOverlapResult& Overlap : Overlaps)
			{
				if (Overlap.bBlockingHit)
				{
					UE_LOG(LogTemp, Log, TEXT("[Ragdoll][Tick] %s blocked by %s (%s)"),
						*Character->GetName(), *GetNameSafe(Overlap.GetComponent()), *GetNameSafe(Overlap.GetActor()));
				}
			}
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

	//확인용 로그임. 물리 에셋과 메시 크기, 중력 설정을 남김
	UE_LOG(LogTemp, Log, TEXT("[Ragdoll][Enter] %s Authority=%d PhysicsAsset=%s Bodies=%d Scale=%s Gravity=%d Mesh=%s Capsule=%s"),
		*Character->GetName(), Character->HasAuthority() ? 1 : 0, *GetNameSafe(Mesh->GetPhysicsAsset()), Mesh->Bodies.Num(),
		*Mesh->GetComponentScale().ToString(), Mesh->IsGravityEnabled() ? 1 : 0,
		*Mesh->GetComponentLocation().ToString(), *Character->GetActorLocation().ToString());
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
