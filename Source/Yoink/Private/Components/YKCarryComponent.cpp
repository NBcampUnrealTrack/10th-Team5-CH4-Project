#include "Components/YKCarryComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Item/YKBaseItem.h"
#include "Net/UnrealNetwork.h"

UYKCarryComponent::UYKCarryComponent()
{
	//운반 상태는 입력과 이벤트로만 바뀌므로 매 프레임 갱신하지 않음
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UYKCarryComponent::BeginPlay()
{
	Super::BeginPlay();

	//쓰러짐은 서버에서 판정하므로 서버에서만 상태 변화를 구독함
	AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		if (UYKStatusEffectComponent* StatusEffect = Owner->FindComponentByClass<UYKStatusEffectComponent>())
		{
			StatusEffect->OnStatusChanged.AddUniqueDynamic(this, &UYKCarryComponent::HandleStatusChanged);
		}
	}
}

void UYKCarryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		if (UYKStatusEffectComponent* StatusEffect = Owner->FindComponentByClass<UYKStatusEffectComponent>())
		{
			StatusEffect->OnStatusChanged.RemoveDynamic(this, &UYKCarryComponent::HandleStatusChanged);
		}

		//캐릭터가 파괴되어도 들고 있던 아이템은 월드에 남김
		if (Owner->HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			ReleaseCarriedItem(EYKItemReleaseReason::Cleanup);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UYKCarryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UYKCarryComponent, CarriedItem);
}

ACharacter* UYKCarryComponent::GetOwnerCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UYKCarryComponent::IsCarrying() const
{
	return IsValid(CarriedItem);
}

bool UYKCarryComponent::HasCarrySocket() const
{
	const ACharacter* Character = GetOwnerCharacter();
	return Character && Character->GetMesh() && Character->GetMesh()->DoesSocketExist(CarrySocketName);
}

void UYKCarryComponent::OnRep_CarriedItem(AYKBaseItem* PreviousItem)
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return;
	}

	if (IsValid(PreviousItem))
	{
		Character->MoveIgnoreActorRemove(PreviousItem);
	}
	if (IsValid(CarriedItem))
	{
		Character->MoveIgnoreActorAdd(CarriedItem);
	}
}

void UYKCarryComponent::HandleStatusChanged(EYKStatusEffect NewStatus)
{
	//T 입력과 실제 피격 모두 서버에서 래그돌로 전환될 때 같은 경로로 놓음
	if (NewStatus == EYKStatusEffect::Ragdoll && IsCarrying())
	{
		ReleaseCarriedItem(EYKItemReleaseReason::Ragdoll);
	}
}

AYKBaseItem* UYKCarryComponent::FindPickupCandidate() const
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return nullptr;
	}

	//아이템의 상호작용 영역이 캐릭터 캡슐과 겹치는 경우만 후보로 삼음
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	TArray<AActor*> Nearby;
	Capsule->GetOverlappingActors(Nearby, AYKBaseItem::StaticClass());

	AYKBaseItem* Candidate = nullptr;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (AActor* Actor : Nearby)
	{
		AYKBaseItem* Item = Cast<AYKBaseItem>(Actor);
		if (!IsValid(Item) || !IsValid(Item->InteractionCollision) || !Item->CanBePickedUp() ||
			!Item->InteractionCollision->IsOverlappingComponent(Capsule))
		{
			continue;
		}

		const double DistanceSq = FVector::DistSquared(Character->GetActorLocation(), Item->InteractionCollision->GetComponentLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			Candidate = Item;
		}
	}
	return Candidate;
}

bool UYKCarryComponent::TryCarry(AYKBaseItem* Item)
{
	ACharacter* Character = GetOwnerCharacter();
	if (!Character || !Character->HasAuthority() || IsCarrying() || !HasCarrySocket())
	{
		return false;
	}

	if (!IsValid(Item) || !Item->CanBePickedUp() || !IsValid(Item->ItemMesh) ||
		Item->ItemMesh->Mobility != EComponentMobility::Movable)
	{
		return false;
	}

	//소켓에 붙었을 때만 아이템 상태를 운반 중으로 바꿈. 실패하면 원래 위치와 물리 상태로 되돌림
	const FTransform Before = Item->GetActorTransform();
	const bool bSimulated = Item->ItemMesh->IsSimulatingPhysics();
	Item->ItemMesh->SetSimulatePhysics(false);
	//소켓에는 위치만 맞추고, 의자가 향하던 방향은 유지함
	const FAttachmentTransformRules CarryRules(EAttachmentRule::SnapToTarget, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false);
	if (!Item->AttachToComponent(Character->GetMesh(), CarryRules, CarrySocketName) ||
		!Item->PickupItem())
	{
		Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Item->SetActorTransform(Before, false, nullptr, ETeleportType::TeleportPhysics);
		Item->ItemMesh->SetSimulatePhysics(bSimulated);
		return false;
	}

	//메시 피벗 대신 현재 자세에서의 밑면 중앙을 머리 소켓에 맞춤
	const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(Item->GetActorTransform());
	const FVector BottomCenter = Bounds.Origin - FVector::UpVector * Bounds.BoxExtent.Z;
	const FVector SocketLocation = Character->GetMesh()->GetSocketLocation(CarrySocketName);
	Item->AddActorWorldOffset(SocketLocation - BottomCenter, false, nullptr, ETeleportType::TeleportPhysics);
	Item->ForceNetUpdate();

	CarriedItem = Item;
	OnRep_CarriedItem(nullptr);
	Character->ForceNetUpdate();
	return true;
}

bool UYKCarryComponent::FindDropTransform(AYKBaseItem* Item, FTransform& OutTransform) const
{
	const ACharacter* Character = GetOwnerCharacter();
	if (!Character)
	{
		return false;
	}

	//아이템 메시의 크기를 기준으로 밑면이 바닥에 닿을 위치를 구함
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	OutTransform = FTransform(FRotator(0.f, Item->GetActorRotation().Yaw, 0.f), FVector::ZeroVector, Item->GetActorScale3D());
	const FBoxSphereBounds Bounds = Item->ItemMesh->CalcBounds(OutTransform);
	const FVector Center = Character->GetActorLocation() + Character->GetActorForwardVector() *
		(Capsule->GetScaledCapsuleRadius() + Bounds.BoxExtent.Size2D() + 5.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemDrop), false, Character);
	Params.AddIgnoredActor(Item);
	FHitResult Hit;

	//캐릭터와 내려놓을 위치 사이에 벽이 있으면 벽 너머에 아이템을 놓을 수 없음
	if (GetWorld()->LineTraceTestByChannel(Character->GetActorLocation(), Center, ECC_Visibility, Params) ||
		!GetWorld()->LineTraceSingleByChannel(Hit, Center, Center - FVector::UpVector *
			(Capsule->GetScaledCapsuleHalfHeight() + 180.f), ECC_Visibility, Params) ||
		!Character->GetCharacterMovement()->IsWalkable(Hit))
	{
		return false;
	}

	const FVector BoxCenter = Hit.ImpactPoint + FVector::UpVector * (Bounds.BoxExtent.Z + 2.f);
	OutTransform.SetLocation(BoxCenter - Bounds.Origin);
	return !GetWorld()->OverlapBlockingTestByChannel(BoxCenter, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeBox(Bounds.BoxExtent), Params);
}

bool UYKCarryComponent::ReleaseCarriedItem(EYKItemReleaseReason Reason)
{
	ACharacter* Character = GetOwnerCharacter();
	AYKBaseItem* Item = CarriedItem;
	if (!Character || !Character->HasAuthority() || !IsValid(Item))
	{
		return false;
	}

	//이미 반납한 아이템을 다시 옮기지 않도록 이 캐릭터가 아직 들고 있는지 확인함
	if (Item->GetAttachParentActor() == Character && Item->ItemState == EItemState::Carried)
	{
		const bool bFall = Reason == EYKItemReleaseReason::Ragdoll;
		FTransform Destination = Item->GetActorTransform();
		if (!bFall)
		{
			FTransform FloorTransform;
			if (FindDropTransform(Item, FloorTransform))
			{
				Destination = FloorTransform;
			}
			else if (Reason == EYKItemReleaseReason::Place)
			{
				return false;
			}
		}

		if (!Item->DropItem())
		{
			return false;
		}

		Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (bFall)
		{
			//바닥으로 옮기지 않고 머리 위치에서 분리해 골반의 속도와 중력으로 떨어뜨림
			static const FName PelvisBone(TEXT("spine"));
			const FVector Velocity = Character->GetMesh()->GetPhysicsLinearVelocity(PelvisBone);
			if (!Item->ItemMesh->IsPhysicsCollisionEnabled())
			{
				Item->ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}
			Item->ItemMesh->SetEnableGravity(true);
			Item->ItemMesh->SetSimulatePhysics(true);
			if (Item->ItemMesh->IsSimulatingPhysics())
			{
				Item->ItemMesh->SetPhysicsLinearVelocity(Velocity);
				Item->ItemMesh->WakeAllRigidBodies();
				UE_LOG(LogTemp, Log, TEXT("[ItemCarry][Server] RagdollDrop=%s Velocity=%s"), *Item->GetName(), *Velocity.ToCompactString());
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[ItemCarry][Server] %s cannot simulate physics; check mesh collision."), *Item->GetName());
				FTransform FloorTransform;
				if (FindDropTransform(Item, FloorTransform))
				{
					Item->SetActorTransform(FloorTransform, false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
		}
		else
		{
			//일반 내려놓기는 바닥에 정지시킴. 이전 래그돌의 물리를 다시 켜지 않음
			Item->SetActorTransform(Destination, false, nullptr, ETeleportType::TeleportPhysics);
		}
		Item->ForceNetUpdate();
	}

	CarriedItem = nullptr;
	OnRep_CarriedItem(Item);
	Character->ForceNetUpdate();
	return true;
}
