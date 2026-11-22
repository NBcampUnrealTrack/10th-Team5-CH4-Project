// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/YKDataTables.h"
#include "YKProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class USoundAttenuation;

//원거리 무기가 쏘는 작은 구. 서버에서만 맞았는지 판정하고, 맞거나 사거리 끝에 닿으면 물리로 떨어진 뒤 사라짐
//무기는 쏘는 순간 내구도가 닳아 없어질 수 있어서, 맞았을 때 필요한 효과 정보를 쏠 때 복사해 들고 감
UCLASS()
class YOINK_API AYKProjectile : public AActor
{
	GENERATED_BODY()

public:
	AYKProjectile();

	//서버에서 SpawnActorDeferred 직후, FinishSpawning 전에 부름
	void Init(AActor* InShooter, AActor* InWeapon, EYKStatusEffect InStatus, float InDamage,
		UNiagaraSystem* InHitParticle, USoundBase* InHitSound, USoundAttenuation* InAttenuation, float InRange, float InSpeed, float InGravityScale);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	//날아가는 속도(cm/s). 쏜 캐릭터의 DT_CharacterStats(ProjectileSpeed)에서 받음
	//클라이언트도 같은 속도로 미리 움직이게 처음 한 번 복제함
	UPROPERTY(Replicated)
	float Speed = 1050.f;

	//포물선으로 날아가게 하는 중력 배율. 클라이언트도 같은 곡선으로 미리 움직이게 처음 한 번 복제함
	UPROPERTY(Replicated)
	float GravityScale = 0.f;

	//공 지름(cm). 쏜 캐릭터의 DT_CharacterStats(ProjectileDiameter)에서 받아 보이는 크기와 판정 크기에 함께 씀. 처음 한 번 복제함
	UPROPERTY(Replicated)
	float Diameter = 28.f;

	//판정 크기 배율. 판정 지름 = Diameter × HitScale. 쏜 캐릭터의 DT_CharacterStats(ProjectileHitScale)에서 받아 처음 한 번 복제함
	UPROPERTY(Replicated)
	float HitScale = 1.f;

	//Diameter에 맞춰 공 메시 크기와 판정 반지름을 맞춤
	void ApplyDiameter();

	//맞거나 사거리 끝에 닿은 뒤 바닥에 처음 닿고 사라지기까지의 시간
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float DestroyDelayAfterGround = 1.f;

	//물리로 바뀐 뒤 바닥에 못 닿아도 이 시간이 지나면 사라짐
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float MaxSpentLifetime = 3.f;

	//맞은 면에서 튕겨 나올 때 남기는 속도 비율
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float BounceSpeedRatio = 0.35f;

	//튕겨 나올 때 위로 더하는 속도(cm/s). 바로 바닥에 붙지 않고 살짝 떠올랐다 떨어짐
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float BounceUpSpeed = 250.f;

	//상태이상 종류로 겉모습을 고름. 클라이언트도 같은 머티리얼을 쓰도록 복제함
	UPROPERTY(ReplicatedUsing = OnRep_Status)
	EYKStatusEffect Status = EYKStatusEffect::None;

	//맞거나 사거리 끝에 닿아 판정이 끝난 상태. 클라이언트는 이 값으로 자체 이동을 멈추고 서버 위치를 따라감
	UPROPERTY(ReplicatedUsing = OnRep_Spent)
	bool bSpent = false;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> StunMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> FrozenMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> DanceMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseColorMaterial;

	UPROPERTY(Replicated)
	TObjectPtr<UNiagaraSystem> HitParticle;
	UPROPERTY(Replicated)
	TObjectPtr<USoundBase> HitSound;
	UPROPERTY(Replicated)
	TObjectPtr<USoundAttenuation> HitAttenuation;

	TWeakObjectPtr<AActor> Shooter;
	float Damage = 0.f;
	float Range = 1000.f;
	bool bTouchedGround = false;
	//판정이 끝나는 순간 물리로 넘겨줄 속도. 맞은 면에서 튕겨 나오는 방향임
	FVector SpentVelocity = FVector::ZeroVector;
	FTimerHandle RangeTimer;
	FTimerHandle DestroyTimer;

	UFUNCTION()
	void OnRep_Status();
	UFUNCTION()
	void OnRep_Spent();
	void ApplyLook();
	void ApplySpentLocally();

	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	//맞았거나 사거리 끝에 닿음. 판정을 끄고 물리로 떨어지게 함
	void BecomeSpent();

	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayHitEffect(FVector_NetQuantize Location);
};
