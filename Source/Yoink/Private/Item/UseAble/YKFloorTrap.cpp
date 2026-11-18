#include "Item/UseAble/YKFloorTrap.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Item/Steal/YKMimicItem.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "Net/UnrealNetwork.h"

AYKFloorTrap::AYKFloorTrap()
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

AYKFloorTrap* AYKFloorTrap::TryPlace(TSubclassOf<AYKFloorTrap> TrapClass, ACharacter* Placer, FString& OutFailReason)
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
	//곰덫과 끈끈이 덫은 따로 셈
	APlayerState* PlacerPlayerState = Placer->GetPlayerState();
	for (TActorIterator<AYKFloorTrap> It(World); It; ++It)
	{
		if (It->GetClass() == TrapClass && It->PlacerState.Get() == PlacerPlayerState && !It->bSprung && !It->IsActorBeingDestroyed())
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
	AYKFloorTrap* Trap = World->SpawnActorDeferred<AYKFloorTrap>(TrapClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Trap)
	{
		Trap->OwnerTeamId = TeamId;
		Trap->PlacerState = PlacerPlayerState;
		Trap->FinishSpawning(SpawnTransform);
	}
	return Trap;
}

void AYKFloorTrap::BeginPlay()
{
	Super::BeginPlay();

	//팀이 오기 전에는 숨겨 둠
	OnRep_OwnerTeamId();
	if (HasAuthority())
	{
		TriggerBox->OnComponentBeginOverlap.AddDynamic(this, &AYKFloorTrap::OnTriggerBeginOverlap);
	}
}

void AYKFloorTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AYKFloorTrap, OwnerTeamId);
	DOREPLIFETIME(AYKFloorTrap, bSprung);
}

void AYKFloorTrap::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AYKPlayerCharacter* Victim = Cast<AYKPlayerCharacter>(OtherActor);
	const int32 VictimTeamId = AYKMimicItem::GetCharacterTeamId(Victim);
	//팀이 없는 경찰과 놓은 팀은 걸리지 않음
	if (!Victim || VictimTeamId == INDEX_NONE || VictimTeamId == OwnerTeamId)
	{
		return;
	}

	//덫 효과는 상태이상과 따로 돌아서 기절 중이어도 걸림
	Victim->ApplyTrapEffect(TrapEffect, EffectDuration, SlowMultiplier);

	//닫힌 덫을 효과가 끝날 때까지 보여 주고 없앰. 그동안 다시 밟히지 않게 판정을 끔
	bSprung = true;
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnRep_Sprung();
	SetLifeSpan(EffectDuration);
}

void AYKFloorTrap::OnRep_OwnerTeamId()
{
	//데디 서버는 화면이 없어 숨겨도 겹침 판정은 그대로 됨
	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	const int32 LocalTeamId = AYKMimicItem::GetCharacterTeamId(LocalController ? Cast<ACharacter>(LocalController->GetPawn()) : nullptr);
	SetActorHiddenInGame(!bSprung && (LocalTeamId == INDEX_NONE || LocalTeamId != OwnerTeamId));
}

void AYKFloorTrap::OnRep_Sprung()
{
	if (bSprung)
	{
		SetActorHiddenInGame(false);
		PlaySprungVisual();
	}
}
