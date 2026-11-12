// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKMeleeWeapon.h"

#include "Animation/AnimInstance.h"
#include "Components/BoxComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

AYKMeleeWeapon::AYKMeleeWeapon()
{
    PrimaryActorTick.bCanEverTick = false;

    //평소에는 꺼 두고 폰만 겹침으로 찾음. 벽에 걸리지 않게 다른 채널은 무시함
    HitCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("HitCollision"));
    HitCollision->SetupAttachment(ItemMesh);
    HitCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HitCollision->SetCollisionObjectType(ECC_WorldDynamic);
    HitCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    HitCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    HitCollision->SetGenerateOverlapEvents(true);
}

void AYKMeleeWeapon::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    //무기마다 박스를 손으로 맞추지 않게 메시 바운드로 맞춤. 박스가 메시에 붙어 있어서 메시 기준 좌표를 그대로 씀
    if (const UStaticMesh* Mesh = ItemMesh->GetStaticMesh())
    {
        const FBox Bounds = Mesh->GetBoundingBox();
        HitCollision->SetRelativeLocation(Bounds.GetCenter());
        HitCollision->SetBoxExtent(Bounds.GetExtent());
    }
}

void AYKMeleeWeapon::BeginPlay()
{
    Super::BeginPlay();

    //판정은 서버에서만 함
    if (HasAuthority())
    {
        HitCollision->OnComponentBeginOverlap.AddDynamic(this, &AYKMeleeWeapon::OnHitCollisionBeginOverlap);
    }
}

void AYKMeleeWeapon::PerformAttack()
{
    const ACharacter* Wielder = Cast<ACharacter>(GetWielder());
    UAnimInstance* AnimInstance = Wielder ? Wielder->GetMesh()->GetAnimInstance() : nullptr;

    //휘두르는 모션이 없으면 끌 시점을 몰라서 켜지 않음
    if (!AnimInstance || !AnimInstance->IsAnyMontagePlaying())
    {
        return;
    }

    EndHitWindow();

    WielderAnimInstance = AnimInstance;
    AnimInstance->OnMontageEnded.AddDynamic(this, &AYKMeleeWeapon::OnWielderMontageEnded);

    //켜는 순간 이미 칼날 안에 있는 대상도 겹침 시작으로 들어옴
    HitCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void AYKMeleeWeapon::OnHitCollisionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    //휘두르던 사람이 무기를 놓았거나 상태이상에 걸렸으면 남은 판정을 끝냄. 다른 사람이 주우면 모션 주인이 달라져서 같이 걸림
    const ACharacter* Wielder = Cast<ACharacter>(GetWielder());
    const UYKStatusEffectComponent* WielderStatus = Wielder ? Wielder->FindComponentByClass<UYKStatusEffectComponent>() : nullptr;
    if (ItemState != EYKItemState::Carried || !Wielder || Wielder->GetMesh()->GetAnimInstance() != WielderAnimInstance.Get() ||
        (WielderStatus && WielderStatus->GetCurrentStatus() != EYKStatusEffect::None))
    {
        FinishSwing();
        return;
    }

    if (!OtherActor || OtherActor == Wielder || OtherActor == this)
    {
        return;
    }

    //캡슐과 메시가 따로 겹쳐도 한 번만 맞힘
    if (HitActors.Contains(OtherActor))
    {
        return;
    }

    const FVector Start = Wielder->GetActorLocation();

    //벽 너머 대상은 맞지 않게 든 사람과 대상 사이가 막혔는지 확인함
    FCollisionQueryParams SightParams;
    SightParams.AddIgnoredActor(this);
    SightParams.AddIgnoredActor(Wielder);
    SightParams.AddIgnoredActor(OtherActor);
    if (GetWorld()->LineTraceTestByChannel(Start, OtherActor->GetActorLocation(), ECC_Visibility, SightParams))
    {
        return;
    }

    //내구도는 공격 한 번당 깎는 값이라 한 번 휘두를 때 처음 맞힌 대상에서만 깎음
    const bool bFirstHit = HitActors.IsEmpty();
    HitActors.Add(OtherActor);

    //칼날이 서버에서 닿은 대상을 든 사람에서 이어 보여 줌
    MC_DrawAttackDebug(Start, OtherActor->GetActorLocation(), 0.0f, true);

    //부수는 건 휘두르기가 끝난 뒤 FinishSwing에서 함
    if (ApplyHitEffect(OtherActor, Wielder->GetActorForwardVector()) && bFirstHit)
    {
        ConsumeHitDurability();
    }
}

void AYKMeleeWeapon::BreakWeapon()
{
    //판정이 끝나는 OnWielderMontageEnded에서 다시 부름
    if (HitCollision->IsCollisionEnabled())
    {
        return;
    }

    Super::BreakWeapon();
}

void AYKMeleeWeapon::OnWielderMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
    FinishSwing();
}

void AYKMeleeWeapon::FinishSwing()
{
    EndHitWindow();

    if (CurrentDurability < DurabilityCost)
    {
        BreakWeapon();
    }
}

void AYKMeleeWeapon::EndHitWindow()
{
    HitCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HitActors.Reset();

    if (UAnimInstance* AnimInstance = WielderAnimInstance.Get())
    {
        AnimInstance->OnMontageEnded.RemoveDynamic(this, &AYKMeleeWeapon::OnWielderMontageEnded);
    }
    WielderAnimInstance.Reset();
}
