#include "Item/UseAble/YKBearTrap.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Item/Steal/YKMimicItem.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "Net/UnrealNetwork.h"

AYKBearTrap::AYKBearTrap()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	//사람만 겹침으로 확인하고 막지는 않음
	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetBoxExtent(FVector(40.0f, 40.0f, 20.0f));
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SetRootComponent(TriggerBox);

	TrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrapMesh"));
	TrapMesh->SetupAttachment(TriggerBox);
	TrapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AYKBearTrap* AYKBearTrap::TryPlace(TSubclassOf<AYKBearTrap> TrapClass, ACharacter* Placer, FString& OutFailReason)
{
	UWorld* World = Placer ? Placer->GetWorld() : nullptr;
	if (!World || !TrapClass || !Placer->HasAuthority())
	{
		OutFailReason = TEXT("NoTrapClass");
		return nullptr;
	}

	//우리 팀 아지트 박스 안에 서 있어야 놓을 수 있음
	const int32 TeamId = AYKMimicItem::GetCharacterTeamId(Placer);
	const FVector PlacerLocation = Placer->GetActorLocation();
	bool bInsideHome = false;
	for (TActorIterator<AYKStealDepositPoint> It(World); It && TeamId != INDEX_NONE; ++It)
	{
		if (It->GetDepositTeamID() == TeamId && AYKMimicItem::IsInsideDeposit(*It, PlacerLocation))
		{
			bInsideHome = true;
			break;
		}
	}
	if (!bInsideHome)
	{
		OutFailReason = TEXT("NotInOwnHideout");
		return nullptr;
	}

	//한 사람당 1개만 둠. 깔아 둔 덫을 누가 밟아 사라져야 다시 깔 수 있음
	APlayerState* PlacerPlayerState = Placer->GetPlayerState();
	for (TActorIterator<AYKBearTrap> It(World); It; ++It)
	{
		if (It->PlacerState.Get() == PlacerPlayerState && !It->IsActorBeingDestroyed())
		{
			OutFailReason = TEXT("AlreadyPlaced");
			return nullptr;
		}
	}

	//발밑 바닥을 찾아 그 위에 놓음
	FCollisionQueryParams FloorParams;
	FloorParams.AddIgnoredActor(Placer);
	FHitResult FloorHit;
	if (!World->LineTraceSingleByChannel(FloorHit, PlacerLocation, PlacerLocation - FVector(0.0f, 0.0f, 500.0f), ECC_Visibility, FloorParams))
	{
		OutFailReason = TEXT("NoFloor");
		return nullptr;
	}

	//팀을 넣은 뒤 스폰을 끝내야 놓자마자 겹친 사람도 팀으로 판정함
	const FTransform SpawnTransform(FRotator(0.0f, Placer->GetActorRotation().Yaw, 0.0f), FloorHit.ImpactPoint);
	AYKBearTrap* Trap = World->SpawnActorDeferred<AYKBearTrap>(TrapClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Trap)
	{
		Trap->OwnerTeamId = TeamId;
		Trap->PlacerState = PlacerPlayerState;
		Trap->FinishSpawning(SpawnTransform);
	}
	return Trap;
}

void AYKBearTrap::BeginPlay()
{
	Super::BeginPlay();

	//팀이 오기 전에는 숨겨 둠
	OnRep_OwnerTeamId();
	if (HasAuthority())
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AYKBearTrap::OnTriggerBeginOverlap);
	}
}

void AYKBearTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AYKBearTrap, OwnerTeamId);
}

void AYKBearTrap::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacter* Victim = Cast<ACharacter>(OtherActor);
	const int32 VictimTeamId = AYKMimicItem::GetCharacterTeamId(Victim);
	//팀이 없는 경찰과 놓은 팀은 걸리지 않음
	if (VictimTeamId == INDEX_NONE || VictimTeamId == OwnerTeamId)
	{
		return;
	}

	//이미 다른 상태이상이면 걸지 못해서 덫을 남겨 둠
	UYKStatusEffectComponent* StatusEffectComponent = Victim->FindComponentByClass<UYKStatusEffectComponent>();
	if (!StatusEffectComponent || StatusEffectComponent->GetCurrentStatus() != EYKStatusEffect::None)
	{
		return;
	}

	//못 움직이게 하는 상태 중 덫에 맞는 기절을 씀
	StatusEffectComponent->ApplyStatus(EYKStatusEffect::Stunned);
	Destroy();
}

void AYKBearTrap::OnRep_OwnerTeamId()
{
	//데디 서버는 화면이 없어 숨겨도 겹침 판정은 그대로 됨
	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	const int32 LocalTeamId = AYKMimicItem::GetCharacterTeamId(LocalController ? Cast<ACharacter>(LocalController->GetPawn()) : nullptr);
	SetActorHiddenInGame(LocalTeamId == INDEX_NONE || LocalTeamId != OwnerTeamId);
}
