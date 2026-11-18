// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKMeleeWeapon.h"

#include "Animation/AnimInstance.h"
#include "Components/YKMeleeHitBoxComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AYKMeleeWeapon::AYKMeleeWeapon()
{
    PrimaryActorTick.bCanEverTick = false;

    static ConstructorHelpers::FObjectFinder<USoundBase> SwingSoundAsset(TEXT("/Game/AYoink/Items/Weapons/Audio/SW_YKMeleeSwing.SW_YKMeleeSwing"));
    SwingSound = SwingSoundAsset.Object;

    //휘두르는 동안 지난 프레임 위치부터 훑어서 폰만 찾음. 콜리전 설정은 컴포넌트가 맡음
    HitCollision = CreateDefaultSubobject<UYKMeleeHitBoxComponent>(TEXT("HitCollision"));
    HitCollision->SetupAttachment(ItemMesh);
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
        //박스를 메시 크기에 맞췄으니 배율은 항상 1임. BP에 0이 저장돼 있으면 판정이 선이 돼서 거의 안 맞음
        HitCollision->SetRelativeScale3D(FVector::OneVector);
    }
}

void AYKMeleeWeapon::BeginPlay()
{
    Super::BeginPlay();

    //판정은 서버에서만 함
    if (HasAuthority())
    {
        HitCollision->OnMeleeHit.AddUObject(this, &AYKMeleeWeapon::OnHitCollisionHit);
    }
}

void AYKMeleeWeapon::PerformAttack()
{
    const ACharacter* Wielder = Cast<ACharacter>(GetWielder());
    UAnimInstance* AnimInstance = Wielder ? Wielder->GetMesh()->GetAnimInstance() : nullptr;

    //휘두르는 모션이 없으면 끌 시점을 몰라서 켜지 않음
    if (!AnimInstance || !AnimInstance->IsAnyMontagePlaying())
    {
        UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s fail=NoSwingMontage"), *GetName());
        return;
    }

    EndHitWindow();

    WielderAnimInstance = AnimInstance;
    //공격 요청 직전에 튼 휘두르기 모션임. 이 모션이 끝날 때만 판정을 끝냄
    SwingMontage = AnimInstance->GetCurrentActiveMontage();
    AnimInstance->OnMontageEnded.AddDynamic(this, &AYKMeleeWeapon::OnWielderMontageEnded);

    MC_PlaySwingSound();

    //켜는 순간 이미 칼날 안에 있는 대상도 바로 확인함
    //확인용 로그임. 판정 박스 실제 크기가 0이면 거의 안 맞음
    UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s begin extent=%s scale=%s"), *GetName(), *HitCollision->GetScaledBoxExtent().ToString(), *HitCollision->GetComponentScale().ToString());
    HitCollision->BeginHitTrace();
}

void AYKMeleeWeapon::MC_PlaySwingSound_Implementation()
{
    if (GetNetMode() != NM_DedicatedServer && SwingSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, SwingSound, GetActorLocation(), 1.0f, 1.0f, 0.0f, WeaponSoundAttenuation);
    }
}

void AYKMeleeWeapon::OnHitCollisionHit(AActor* OtherActor)
{
    //휘두르던 사람이 무기를 놓았거나 상태이상에 걸렸으면 남은 판정을 끝냄. 다른 사람이 주우면 모션 주인이 달라져서 같이 걸림
    const ACharacter* Wielder = Cast<ACharacter>(GetWielder());
    const UYKStatusEffectComponent* WielderStatus = Wielder ? Wielder->FindComponentByClass<UYKStatusEffectComponent>() : nullptr;
    if (ItemState != EYKItemState::Carried || !Wielder || Wielder->GetMesh()->GetAnimInstance() != WielderAnimInstance.Get() ||
        (WielderStatus && WielderStatus->GetCurrentStatus() != EYKStatusEffect::None))
    {
        UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s fail=WielderChanged target=%s"), *GetName(), *GetNameSafe(OtherActor));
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
    //양쪽 캐릭터가 들고 있는 아이템은 벽 검사에서 제외함
    TArray<AActor*> AttachedActors;
    Wielder->GetAttachedActors(AttachedActors);
    OtherActor->GetAttachedActors(AttachedActors, false);
    SightParams.AddIgnoredActors(AttachedActors);
    if (GetWorld()->LineTraceTestByChannel(Start, OtherActor->GetActorLocation(), ECC_Visibility, SightParams))
    {
        UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s fail=SightBlocked target=%s"), *GetName(), *OtherActor->GetName());
        return;
    }

    //효과가 걸린 대상만 맞힌 것으로 셈. 이미 쓰러진 대상을 먼저 스쳐도 이번 휘두르기의 내구도 소모가 건너뛰어지지 않음
    if (!ApplyHitEffect(OtherActor, Wielder->GetActorForwardVector()))
    {
        UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s fail=EffectNotApplied target=%s (무적 또는 이미 상태이상)"), *GetName(), *OtherActor->GetName());
        return;
    }
    UE_LOG(LogTemp, Log, TEXT("[MeleeHit] %s hit=%s"), *GetName(), *OtherActor->GetName());

    //내구도는 공격 한 번당 깎는 값이라 한 번 휘두를 때 처음 맞힌 대상에서만 깎음
    const bool bFirstHit = HitActors.IsEmpty();
    HitActors.Add(OtherActor);

    //칼날이 서버에서 닿은 대상을 든 사람에서 이어 보여 줌
    MC_DrawAttackDebug(Start, OtherActor->GetActorLocation(), 0.0f, true);
    //겹침 판정이라 맞은 점이 없어서 대상 중심에 띄움
    MC_PlayHitEffect(OtherActor->GetActorLocation());

    //부수는 건 휘두르기가 끝난 뒤 FinishSwing에서 함
    if (bFirstHit)
    {
        ConsumeHitDurability();
    }
}

void AYKMeleeWeapon::BreakWeapon()
{
    //판정이 끝나는 OnWielderMontageEnded에서 다시 부름
    if (HitCollision->IsHitTracing())
    {
        return;
    }

    Super::BreakWeapon();
}

void AYKMeleeWeapon::OnWielderMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
    //연속 공격이면 새 모션을 튼 뒤에 이전 모션 끝 알림이 늦게 옴. 이번 휘두르기 모션이 아니면 판정을 끄지 않음
    if (Montage != SwingMontage.Get())
    {
        return;
    }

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
    HitCollision->EndHitTrace();
    HitActors.Reset();

    if (UAnimInstance* AnimInstance = WielderAnimInstance.Get())
    {
        AnimInstance->OnMontageEnded.RemoveDynamic(this, &AYKMeleeWeapon::OnWielderMontageEnded);
    }
    WielderAnimInstance.Reset();
    SwingMontage.Reset();
}
