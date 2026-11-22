// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKPersistentItemSpawnVolume.h"

#include "Item/YKBaseItem.h"
#include "Item/YKItemSpawnLocationModifier.h"

#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"


AYKPersistentItemSpawnVolume::AYKPersistentItemSpawnVolume()
{
    PrimaryActorTick.bCanEverTick = false;

    // 영역 이탈 감지를 위한 충돌 설정
    SpawnCollision->SetCollisionEnabled(
        ECollisionEnabled::QueryOnly
    );

    SpawnCollision->SetCollisionObjectType(ECC_WorldDynamic);

    SpawnCollision->SetCollisionResponseToAllChannels(ECR_Ignore);

    SpawnCollision->SetCollisionResponseToChannel(
        ECC_WorldDynamic,
        ECR_Overlap
    );

    SpawnCollision->SetGenerateOverlapEvents(true);
}


// 게임 시작
void AYKPersistentItemSpawnVolume::BeginPlay()
{
    Super::BeginPlay();

    if (!HasAuthority())
    {
        return;
    }

    if (!IsValid(SpawnCollision))
    {
        return;
    }

    // 영역 이탈 이벤트 등록
    SpawnCollision->OnComponentEndOverlap.AddDynamic(
        this,
        &AYKPersistentItemSpawnVolume::OnItemEndOverlap
    );

    // 초기 아이템 생성
    SpawnInitialItems();
}


// 초기 아이템 생성
void AYKPersistentItemSpawnVolume::SpawnInitialItems()
{
    if (!HasAuthority())
    {
        return;
    }

    if (ItemClasses.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("PersistentSpawnVolume: ItemClasses is empty."));
        return;
    }

    if (MinSpawnCount < 0 || MaxSpawnCount < MinSpawnCount)
    {
        UE_LOG(LogTemp, Error,
            TEXT("PersistentSpawnVolume: Invalid spawn count."));
        return;
    }

    const int32 RandomSpawnCount = FMath::RandRange(
        MinSpawnCount,
        MaxSpawnCount
    );

    UE_LOG(LogTemp, Log,
        TEXT("PersistentSpawnVolume: Spawning %d items."),
        RandomSpawnCount);

    for (int32 i = 0; i < RandomSpawnCount; ++i)
    {
        const int32 RandomIndex = FMath::RandRange(
            0,
            ItemClasses.Num() - 1
        );

        TSubclassOf<AYKBaseItem> SelectedClass =
            ItemClasses[RandomIndex];

        if (!SelectedClass)
        {
            continue;
        }

        SpawnItemDirect(SelectedClass);
    }
}


// 아이템 직접 생성
AYKBaseItem* AYKPersistentItemSpawnVolume::SpawnItemDirect(
    TSubclassOf<AYKBaseItem> ItemClass)
{
    if (!HasAuthority() ||
        !IsValid(SpawnCollision) ||
        !ItemClass)
    {
        return nullptr;
    }

    // 스폰 영역 크기
    const FVector Extent =
        SpawnCollision->GetUnscaledBoxExtent();

    const FTransform BoxTransform =
        SpawnCollision->GetComponentTransform();

    // 바닥 탐색 설정
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(this);

    // 스폰 금지 영역 수집
    TArray<AYKItemSpawnLocationModifier*> LocationModifiers;

    for (TActorIterator<AYKItemSpawnLocationModifier> It(GetWorld());
        It;
        ++It)
    {
        LocationModifiers.Add(*It);
    }

    // 랜덤 위치 계산
    const FVector LocalOffset(
        FMath::FRandRange(-Extent.X, Extent.X),
        FMath::FRandRange(-Extent.Y, Extent.Y),
        Extent.Z
    );

    const FVector TraceStart =
        BoxTransform.TransformPosition(LocalOffset)
        + FVector(0.0f, 0.0f, 50.0f);

    const FVector TraceEnd =
        TraceStart - FVector(0.0f, 0.0f, FloorTraceDistance);

    FHitResult HitResult;

    bool bHitFloor = GetWorld()->LineTraceSingleByChannel(
        HitResult,
        TraceStart,
        TraceEnd,
        ECC_Visibility,
        QueryParams
    );

    if (!bHitFloor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("PersistentSpawnVolume: Floor not found."));

        return nullptr;
    }

    // 스폰 금지 영역 검사
    for (const AYKItemSpawnLocationModifier* Modifier : LocationModifiers)
    {
        FVector MovedPoint = HitResult.ImpactPoint;

        if (IsValid(Modifier) && Modifier->PushOutside(MovedPoint))
        {
            bHitFloor = GetWorld()->LineTraceSingleByChannel(
                HitResult,
                FVector(MovedPoint.X, MovedPoint.Y, TraceStart.Z),
                FVector(MovedPoint.X, MovedPoint.Y, TraceEnd.Z),
                ECC_Visibility,
                QueryParams
            );

            break;
        }
    }

    if (!bHitFloor)
    {
        return nullptr;
    }

    const FTransform SpawnTransform(
        FRotator::ZeroRotator,
        HitResult.ImpactPoint
    );

    // SpawnManager 없이 직접 생성
    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Owner = this;
    SpawnParameters.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AYKBaseItem* SpawnedItem = GetWorld()->SpawnActor<AYKBaseItem>(
        ItemClass,
        SpawnTransform,
        SpawnParameters
    );

    if (!IsValid(SpawnedItem))
    {
        return nullptr;
    }

    // 메시 바닥 위치 보정
    if (IsValid(SpawnedItem->ItemMesh) &&
        SpawnedItem->ItemMesh->GetStaticMesh())
    {
        const FBox MeshBounds =
            SpawnedItem->ItemMesh->Bounds.GetBox();

        if (MeshBounds.IsValid)
        {
            FVector CorrectedLocation =
                SpawnedItem->GetActorLocation();

            CorrectedLocation.Z +=
                HitResult.ImpactPoint.Z - MeshBounds.Min.Z + 1.0f;

            SpawnedItem->SetActorLocation(
                CorrectedLocation,
                false,
                nullptr,
                ETeleportType::TeleportPhysics
            );
        }
    }

    // 생성된 아이템 추적 등록
    OnItemSpawned(SpawnedItem);

    UE_LOG(LogTemp, Log,
        TEXT("PersistentSpawnVolume: Spawned %s."),
        *ItemClass->GetName());

    return SpawnedItem;
}


// 아이템 생성 성공 시 추적
void AYKPersistentItemSpawnVolume::OnItemSpawned(
    AYKBaseItem* SpawnedItem)
{
    if (!HasAuthority() || !IsValid(SpawnedItem))
    {
        return;
    }

    const TWeakObjectPtr<AYKBaseItem> ItemKey(SpawnedItem);

    if (TrackedItems.Contains(ItemKey))
    {
        return;
    }

    TrackedItems.Add(
        ItemKey,
        SpawnedItem->GetClass()
    );

    SpawnedItem->OnDestroyed.AddDynamic(
        this,
        &AYKPersistentItemSpawnVolume::OnTrackedItemDestroyed
    );
}


// 아이템이 영역 밖으로 나갔을 때
void AYKPersistentItemSpawnVolume::OnItemEndOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex)
{
    if (!HasAuthority())
    {
        return;
    }

    AYKBaseItem* Item = Cast<AYKBaseItem>(OtherActor);

    if (!IsValid(Item))
    {
        return;
    }

    // 아이템의 실제 상호작용 Collision만 확인
    if (OtherComp != Item->InteractionCollision.Get())
    {
        return;
    }

    const TWeakObjectPtr<AYKBaseItem> ItemKey(Item);

    TSubclassOf<AYKBaseItem>* FoundClass =
        TrackedItems.Find(ItemKey);

    // 이 볼륨이 생성한 아이템이 아니면 무시
    if (!FoundClass)
    {
        return;
    }

    TSubclassOf<AYKBaseItem> ItemClass = *FoundClass;

    // 추적 해제
    TrackedItems.Remove(ItemKey);

    Item->OnDestroyed.RemoveDynamic(
        this,
        &AYKPersistentItemSpawnVolume::OnTrackedItemDestroyed
    );

    UE_LOG(LogTemp, Log,
        TEXT("PersistentSpawnVolume: Item left volume: %s"),
        *ItemClass->GetName());

    // 동일한 종류의 아이템 재생성
    RespawnItem(ItemClass);
}


// 추적 중인 아이템이 파괴됐을 때
void AYKPersistentItemSpawnVolume::OnTrackedItemDestroyed(
    AActor* DestroyedActor)
{
    if (!HasAuthority())
    {
        return;
    }

    AYKBaseItem* Item = Cast<AYKBaseItem>(DestroyedActor);

    if (!Item)
    {
        return;
    }

    const TWeakObjectPtr<AYKBaseItem> ItemKey(Item);

    TSubclassOf<AYKBaseItem>* FoundClass =
        TrackedItems.Find(ItemKey);

    // 이미 영역을 벗어난 아이템이면 무시
    if (!FoundClass)
    {
        return;
    }

    TSubclassOf<AYKBaseItem> ItemClass = *FoundClass;

    TrackedItems.Remove(ItemKey);

    UE_LOG(LogTemp, Log,
        TEXT("PersistentSpawnVolume: Item destroyed: %s"),
        *ItemClass->GetName());

    RespawnItem(ItemClass);
}


// 동일한 종류의 아이템 재생성
void AYKPersistentItemSpawnVolume::RespawnItem(
    TSubclassOf<AYKBaseItem> ItemClass)
{
    if (!HasAuthority() || !ItemClass)
    {
        return;
    }

    AYKBaseItem* NewItem = SpawnItemDirect(ItemClass);

    if (!IsValid(NewItem))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("PersistentSpawnVolume: Failed to respawn %s."),
            *ItemClass->GetName());
    }
}