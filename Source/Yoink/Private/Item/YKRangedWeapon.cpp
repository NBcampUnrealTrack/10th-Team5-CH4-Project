// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKRangedWeapon.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Item/YKProjectile.h"
#include "Characters/YKPlayerCharacter.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"

AYKRangedWeapon::AYKRangedWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AYKRangedWeapon::ApplyWeaponData(const FYKItemData& Data)
{
    Super::ApplyWeaponData(Data);

    AttackRange = Data.AttackRange;
}

void AYKRangedWeapon::PerformAttack()
{
    // 실제 발사 동작
    Fire();
}

void AYKRangedWeapon::Fire()
{
    APawn* Wielder = Cast<APawn>(GetWielder());
    if (!Wielder || !HasAuthority())
    {
        return;
    }

    //방향은 GetBaseAimRotation. 플레이어 캐릭터는 이 함수가 몸 정면(수평)을 돌려줌
    const FVector Forward = Wielder->GetBaseAimRotation().Vector();

    //손에 든 총 메시에서 쏘는 방향으로 가장 끝인 점에서 나감. 메시가 없으면 몸 중심에서 나감
    FVector Start = Wielder->GetActorLocation();
    if (ItemMesh && ItemMesh->GetStaticMesh())
    {
        const FBoxSphereBounds Bounds = ItemMesh->Bounds;
        const FVector Extent = Bounds.BoxExtent;
        const float Reach = FMath::Abs(Extent.X * Forward.X) + FMath::Abs(Extent.Y * Forward.Y) + FMath::Abs(Extent.Z * Forward.Z);
        Start = Bounds.Origin + Forward * (Reach + 10.0f);
    }

    //투사체 속도·중력은 쏜 캐릭터 수치에서 읽음. 플레이어가 아니면 기본값
    const AYKPlayerCharacter* Shooter = Cast<AYKPlayerCharacter>(Wielder);
    const FYKCharacterStatsRow DefaultStats;
    const float ProjectileSpeed = Shooter ? Shooter->GetCharacterStats().ProjectileSpeed : DefaultStats.ProjectileSpeed;
    const float GravityScale = Shooter ? Shooter->GetCharacterStats().ProjectileGravityScale : DefaultStats.ProjectileGravityScale;
    const FVector Direction = CalculateLaunchDirection(Start, Forward, ProjectileSpeed, GravityScale);

    const FTransform SpawnTransform(Direction.Rotation(), Start);
    AYKProjectile* Projectile = GetWorld()->SpawnActorDeferred<AYKProjectile>(AYKProjectile::StaticClass(), SpawnTransform,
        Wielder, Wielder, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Projectile)
    {
        //전기총은 표에 기절(Stunned)로 적혀 있어도 감전(Shocked)을 검. 기절 시간과 감전 시간을 따로 두기 위함
        static const FName StunGunId(TEXT("전기총"));
        const EYKStatusEffect Status = ItemID == StunGunId ? EYKStatusEffect::Shocked : HitStatusEffect;
        //무기는 아래에서 내구도가 다 닳아 없어질 수 있어서 맞았을 때 쓸 정보를 지금 넘김
        Projectile->Init(Wielder, this, Status, WeaponDamage,
            HitParticle, HitSound, WeaponSoundAttenuation, AttackRange, ProjectileSpeed, GravityScale);
        UGameplayStatics::FinishSpawningActor(Projectile, SpawnTransform);
    }

    //맞든 안 맞든 쏘는 순간 내구도를 깎음. 다 닳으면 여기서 무기가 없어짐
    ConsumeHitDurability();
}

FVector AYKRangedWeapon::CalculateLaunchDirection(const FVector& Start, const FVector& Forward, float Speed, float GravityScale) const
{
    const float Gravity = FMath::Abs(GetWorld()->GetGravityZ()) * GravityScale;
    const FVector Flat = Forward.GetSafeNormal2D();
    if (Gravity <= KINDA_SMALL_NUMBER || Speed <= 0.0f || Flat.IsNearlyZero())
    {
        return Forward;
    }

    //발밑 바닥까지의 높이. 바닥을 못 찾으면 손 높이쯤으로 봄
    float Height = 80.0f;
    FHitResult FloorHit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(GetWielder());
    if (GetWorld()->LineTraceSingleByChannel(FloorHit, Start, Start - FVector::UpVector * 500.0f, ECC_Visibility, Params))
    {
        Height = FMath::Max(0.0f, static_cast<float>(Start.Z - FloorHit.ImpactPoint.Z));
    }

    //평지에 떨어지는 거리가 사거리와 가장 가까운 각도를 낮은 각도부터 찾음. 위로 너무 높이 띄우지 않게 30도까지만 봄
    auto LandingDistance = [&](float Degrees)
    {
        const float Radians = FMath::DegreesToRadians(Degrees);
        const float Vx = Speed * FMath::Cos(Radians);
        const float Vz = Speed * FMath::Sin(Radians);
        const float Time = (Vz + FMath::Sqrt(Vz * Vz + 2.0f * Gravity * Height)) / Gravity;
        return Vx * Time;
    };
    float BestDegrees = 0.0f;
    float BestError = TNumericLimits<float>::Max();
    for (float Degrees = -10.0f; Degrees <= 30.0f; Degrees += 0.5f)
    {
        const float Error = FMath::Abs(LandingDistance(Degrees) - AttackRange);
        if (Error < BestError)
        {
            BestError = Error;
            BestDegrees = Degrees;
        }
    }
    const float Radians = FMath::DegreesToRadians(BestDegrees);
    return Flat * FMath::Cos(Radians) + FVector::UpVector * FMath::Sin(Radians);
}
