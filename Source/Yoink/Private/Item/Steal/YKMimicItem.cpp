#include "Item/Steal/YKMimicItem.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Core/YKPlayerState.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Item/Steal/YKMimicDancer.h"
#include "Item/Steal/YKStealDepositPoint.h"

AYKMimicItem::AYKMimicItem()
{
	//발동 확인은 서버 Tick에서 함. 클라이언트는 BeginPlay에서 끔
	PrimaryActorTick.bCanEverTick = true;
}

AYKMimicItem* AYKMimicItem::TryPlace(TSubclassOf<AYKMimicItem> MimicClass, ACharacter* Placer, FString& OutFailReason)
{
	UWorld* World = Placer ? Placer->GetWorld() : nullptr;
	if (!World || !MimicClass || !Placer->HasAuthority())
	{
		OutFailReason = TEXT("NoMimicClass");
		return nullptr;
	}

	const int32 TeamId = GetCharacterTeamId(Placer);
	const FVector PlacerLocation = Placer->GetActorLocation();

	//우리 팀 아지트 박스 안에 서 있어야 놓을 수 있음
	AYKStealDepositPoint* HomeDeposit = nullptr;
	for (TActorIterator<AYKStealDepositPoint> It(World); It; ++It)
	{
		if (It->GetDepositTeamID() == TeamId && IsInsideDeposit(*It, PlacerLocation))
		{
			HomeDeposit = *It;
			break;
		}
	}
	if (!HomeDeposit)
	{
		OutFailReason = TEXT("NotInOwnHideout");
		return nullptr;
	}

	//팀당 1개만 둠. 이미 있으면 같은 팀 다른 사람도 못 만듦
	for (TActorIterator<AYKMimicItem> It(World); It; ++It)
	{
		if (It->OwnerTeamId == TeamId && !It->IsActorBeingDestroyed())
		{
			OutFailReason = TEXT("TeamAlreadyHasMimic");
			return nullptr;
		}
	}

	//발밑 바닥을 찾아 그 위에 놓음
	FCollisionQueryParams FloorParams;
	FloorParams.AddIgnoredActor(Placer);
	FHitResult FloorHit;
	const FVector TraceEnd = PlacerLocation - FVector(0.0f, 0.0f, 500.0f);
	if (!World->LineTraceSingleByChannel(FloorHit, PlacerLocation, TraceEnd, ECC_Visibility, FloorParams))
	{
		OutFailReason = TEXT("NoFloor");
		return nullptr;
	}

	const FTransform SpawnTransform(FRotator(0.0f, Placer->GetActorRotation().Yaw, 0.0f), FloorHit.ImpactPoint);
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYKMimicItem* Mimic = World->SpawnActor<AYKMimicItem>(MimicClass, SpawnTransform, SpawnParams);
	if (Mimic)
	{
		//피벗 대신 메시 밑면을 바닥에 맞춰 묻히거나 뜨지 않게 함
		Mimic->AddActorWorldOffset(FVector(0.0f, 0.0f, FloorHit.ImpactPoint.Z - Mimic->ItemMesh->Bounds.GetBox().Min.Z),
			false, nullptr, ETeleportType::TeleportPhysics);
		Mimic->OwnerTeamId = TeamId;
		Mimic->HomeDepositPoint = HomeDeposit;
	}
	return Mimic;
}

bool AYKMimicItem::CanBeCarriedBy(const ACharacter* Carrier) const
{
	return GetCharacterTeamId(Carrier) != OwnerTeamId;
}

int32 AYKMimicItem::GetCurrentItemValue() const
{
	return 0;
}

void AYKMimicItem::BeginPlay()
{
	Super::BeginPlay();

	SetActorTickEnabled(HasAuthority());
}

void AYKMimicItem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (ItemState != EYKItemState::Carried)
	{
		return;
	}

	//운반 컴포넌트가 캐릭터 메시에 붙여 두므로 붙은 대상이 들고 있는 사람임
	ACharacter* Carrier = Cast<ACharacter>(GetAttachParentActor());
	const AYKStealDepositPoint* HomeDeposit = HomeDepositPoint.Get();
	if (!Carrier || !HomeDeposit || GetCharacterTeamId(Carrier) == OwnerTeamId)
	{
		return;
	}

	if (!IsInsideDeposit(HomeDeposit, Carrier->GetActorLocation()))
	{
		Reveal(Carrier);
	}
}

void AYKMimicItem::Reveal(ACharacter* Carrier)
{
	//스턴은 들고 있던 걸 떨어뜨리지 않아서 먼저 손에서 뗌
	if (UYKCarryComponent* CarryComponent = Carrier->FindComponentByClass<UYKCarryComponent>())
	{
		CarryComponent->ReleaseCarriedItem(EYKItemReleaseReason::Cleanup);
	}

	if (UYKStatusEffectComponent* StatusEffectComponent = Carrier->FindComponentByClass<UYKStatusEffectComponent>())
	{
		StatusEffectComponent->ApplyStatus(EYKStatusEffect::Stunned);
	}

	if (DancerClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AYKMimicDancer* Dancer = GetWorld()->SpawnActor<AYKMimicDancer>(DancerClass, GetActorTransform(), SpawnParams))
		{
			Dancer->StartDance(Carrier);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Mimic][Server] %s revealed on %s."), *GetName(), *Carrier->GetName());
	Destroy();
}

bool AYKMimicItem::IsInsideDeposit(const AYKStealDepositPoint* DepositPoint, const FVector& Location)
{
	//DepositPoint의 루트가 아지트 박스임
	const UBoxComponent* DepositBox = DepositPoint ? Cast<UBoxComponent>(DepositPoint->GetRootComponent()) : nullptr;
	if (!DepositBox)
	{
		return false;
	}

	//박스 기준 좌표로 바꾸면 크기는 스케일 적용 전 값과 비교하면 됨
	const FVector LocalLocation = DepositBox->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = DepositBox->GetUnscaledBoxExtent();
	return FMath::Abs(LocalLocation.X) <= Extent.X && FMath::Abs(LocalLocation.Y) <= Extent.Y && FMath::Abs(LocalLocation.Z) <= Extent.Z;
}

int32 AYKMimicItem::GetCharacterTeamId(const ACharacter* Character)
{
	const AYKPlayerState* PlayerState = Character ? Character->GetPlayerState<AYKPlayerState>() : nullptr;
	//아지트 DepositTeamID는 int32라서 Team0=0, Team1=1 번호로 맞춰 비교함
	if (!PlayerState || PlayerState->GetTeamId() == EYKTeam::None)
	{
		return INDEX_NONE;
	}
	return static_cast<int32>(PlayerState->GetTeamId());
}
