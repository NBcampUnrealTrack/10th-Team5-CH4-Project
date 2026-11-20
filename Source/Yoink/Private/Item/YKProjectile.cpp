// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKProjectile.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Item/YKBaseWeapon.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AYKProjectile::AYKProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);

	//플레이어 캡슐과 벽에 막혀 Hit 이벤트가 오게 함
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(8.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetNotifyRigidBodyCollision(true);
	Collision->CanCharacterStepUpOn = ECB_No;
	RootComponent = Collision;

	//엔진 기본 구(지름 100)를 15cm로 줄여 씀
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.15f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}

	//상태이상마다 다른 겉모습. 춤은 전용 머티리얼이 없어 기본 머티리얼 색만 바꿔 씀
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StunAsset(TEXT("/Game/AYoink/Characters/Materials/M_Cat_StunOverlay.M_Cat_StunOverlay"));
	StunMaterial = StunAsset.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FrozenAsset(TEXT("/Game/AYoink/Characters/Materials/M_FrozenIceChunk.M_FrozenIceChunk"));
	FrozenMaterial = FrozenAsset.Object;
	//트럼펫(춤): 거울 타일이 반짝이는 미러볼. 에셋이 없으면 기본 머티리얼을 분홍으로 씀
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> DanceAsset(TEXT("/Game/AYoink/Items/Weapons/Effects/M_Projectile_Dance.M_Projectile_Dance"));
	DanceMaterial = DanceAsset.Get();
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseColorMaterial = BaseAsset.Object;

	//중력 없이 정면으로 날아감. 방향은 스폰 회전을 따름
	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
}

void AYKProjectile::Init(AActor* InShooter, AActor* InWeapon, EYKStatusEffect InStatus, float InDamage,
	UNiagaraSystem* InHitParticle, USoundBase* InHitSound, USoundAttenuation* InAttenuation, float InRange, float InSpeed, float InGravityScale)
{
	//크기는 무기 코드를 거치지 않고 쏜 캐릭터의 DT_CharacterStats에서 직접 읽음. 플레이어가 아니면 표 기본값
	const AYKPlayerCharacter* ShooterCharacter = Cast<AYKPlayerCharacter>(InShooter);
	const FYKCharacterStatsRow DefaultStats;
	const FYKCharacterStatsRow& Stats = ShooterCharacter ? ShooterCharacter->GetCharacterStats() : DefaultStats;
	Diameter = FMath::Max(5.f, Stats.ProjectileDiameter);
	HitScale = FMath::Clamp(Stats.ProjectileHitScale, 0.1f, 3.f);
	ApplyDiameter();
	Speed = FMath::Max(100.f, InSpeed);
	GravityScale = FMath::Max(0.f, InGravityScale);
	Movement->ProjectileGravityScale = GravityScale;
	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;
	Shooter = InShooter;
	Status = InStatus;
	Damage = InDamage;
	HitParticle = InHitParticle;
	HitSound = InHitSound;
	HitAttenuation = InAttenuation;
	Range = FMath::Max(1.f, InRange);
	SetOwner(InShooter);
	//쏜 사람과 총에는 막히지 않게 함
	Collision->IgnoreActorWhenMoving(InShooter, true);
	Collision->IgnoreActorWhenMoving(InWeapon, true);
}

void AYKProjectile::BeginPlay()
{
	Super::BeginPlay();
	//클라이언트는 복제받은 크기·속도·중력으로 맞춤
	ApplyDiameter();
	Movement->MaxSpeed = Speed;
	Movement->ProjectileGravityScale = GravityScale;
	Movement->Velocity = GetActorForwardVector() * Speed;
	Collision->OnComponentHit.AddDynamic(this, &AYKProjectile::HandleHit);
	ApplyLook();

	if (HasAuthority())
	{
		//사거리 끝에 닿을 시간에 판정을 끝냄
		//보통은 바닥에 닿아 끝나고, 못 닿는 곳(난간 밖 등)으로 날아가면 예상 비행 시간의 1.5배에 끝냄
		const float HorizontalSpeed = FMath::Max(1.f, Speed * static_cast<float>(GetActorForwardVector().Size2D()));
		GetWorldTimerManager().SetTimer(RangeTimer, this, &AYKProjectile::BecomeSpent, Range / HorizontalSpeed * 1.5f, false);
	}
	else if (AActor* MyOwner = GetOwner())
	{
		//클라이언트도 쏜 사람 캡슐에 막혀 멈추지 않게 함
		Collision->IgnoreActorWhenMoving(MyOwner, true);
	}
}

void AYKProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKProjectile, Status);
	DOREPLIFETIME_CONDITION(AYKProjectile, Speed, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AYKProjectile, GravityScale, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AYKProjectile, Diameter, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AYKProjectile, HitScale, COND_InitialOnly);
	DOREPLIFETIME(AYKProjectile, bSpent);
	//맞은 자리 효과는 모든 클라이언트가 재생해서 에셋 참조를 같이 복제함
	DOREPLIFETIME(AYKProjectile, HitParticle);
	DOREPLIFETIME(AYKProjectile, HitSound);
	DOREPLIFETIME(AYKProjectile, HitAttenuation);
}

void AYKProjectile::ApplyDiameter()
{
	//엔진 기본 구는 지름 100cm라서 지름/100 배로 줄이고, 판정 반지름은 지름의 절반에 판정 배율을 곱함
	Mesh->SetRelativeScale3D(FVector(Diameter / 100.f));
	Collision->SetSphereRadius(Diameter * 0.5f * HitScale);
}

void AYKProjectile::OnRep_Status()
{
	ApplyLook();
}

void AYKProjectile::ApplyLook()
{
	switch (Status)
	{
	case EYKStatusEffect::Stunned:
	case EYKStatusEffect::Shocked:
		if (StunMaterial)
		{
			Mesh->SetMaterial(0, StunMaterial);
		}
		break;
	case EYKStatusEffect::Frozen:
		if (FrozenMaterial)
		{
			Mesh->SetMaterial(0, FrozenMaterial);
		}
		break;
	case EYKStatusEffect::Dancing:
		if (DanceMaterial)
		{
			Mesh->SetMaterial(0, DanceMaterial);
		}
		else if (BaseColorMaterial)
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(BaseColorMaterial, this);
			Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.35f, 0.75f));
			Mesh->SetMaterial(0, Dynamic);
		}
		break;
	default:
		break;
	}
}

void AYKProjectile::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!HasAuthority() || OtherActor == this || OtherActor == Shooter.Get())
	{
		return;
	}

	if (bSpent)
	{
		//판정이 끝난 뒤 처음 무언가에 닿으면 잠시 뒤 사라짐
		if (!bTouchedGround)
		{
			bTouchedGround = true;
			GetWorldTimerManager().SetTimer(DestroyTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Destroy(); }),
				DestroyDelayAfterGround, false);
		}
		return;
	}

	if (Cast<APawn>(OtherActor))
	{
		const FVector Direction = Movement->Velocity.GetSafeNormal();
		//감전은 맞은 캐릭터가 상태를 보고 물건 떨어뜨리기·옮기기를 스스로 처리함
		const bool bApplied = AYKBaseWeapon::ApplyHitEffectTo(OtherActor, Direction, Status, Damage, Shooter.Get());
		if (bApplied)
		{
			MC_PlayHitEffect(Hit.ImpactPoint);
		}
		UE_LOG(LogTemp, Log, TEXT("[Projectile][Server] %s hit %s Applied=%d"), *GetName(), *GetNameSafe(OtherActor), bApplied);
	}
	//맞은 면(캐릭터·벽)에 거울 반사한 방향으로 튕겨 나옴
	FVector Incoming = Movement->Velocity;
	if (Incoming.IsNearlyZero())
	{
		Incoming = GetActorForwardVector() * Speed;
	}
	const FVector Normal = Hit.ImpactNormal.IsNearlyZero() ? -Incoming.GetSafeNormal() : FVector(Hit.ImpactNormal);
	SpentVelocity = Incoming.MirrorByVector(Normal) * BounceSpeedRatio + FVector::UpVector * BounceUpSpeed;
	BecomeSpent();
}

void AYKProjectile::BecomeSpent()
{
	if (!HasAuthority() || bSpent)
	{
		return;
	}
	bSpent = true;
	GetWorldTimerManager().ClearTimer(RangeTimer);
	ApplySpentLocally();
	ForceNetUpdate();
	//바닥에 못 닿는 곳으로 떨어져도 결국 사라짐
	SetLifeSpan(MaxSpentLifetime);
}

void AYKProjectile::OnRep_Spent()
{
	if (bSpent)
	{
		ApplySpentLocally();
	}
}

void AYKProjectile::ApplySpentLocally()
{
	//사거리 끝에서 판정이 끝나면 날던 방향으로 조금 더 나가며 떨어짐
	const FVector Velocity = SpentVelocity.IsNearlyZero() ? Movement->Velocity * 0.2f : SpentVelocity;
	Movement->StopMovementImmediately();
	Movement->SetComponentTickEnabled(false);
	//떨어지는 공이 플레이어를 밀지 않게 캐릭터는 통과함
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	if (HasAuthority())
	{
		//서버만 물리로 떨어뜨리고 클라이언트는 복제된 위치를 따라감
		Collision->SetSimulatePhysics(true);
		Collision->SetEnableGravity(true);
		Collision->SetPhysicsLinearVelocity(Velocity);
	}
}

void AYKProjectile::MC_PlayHitEffect_Implementation(FVector_NetQuantize Location)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (HitParticle)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitParticle, Location);
	}
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Location, 1.0f, 1.0f, 0.0f, HitAttenuation);
	}
}
