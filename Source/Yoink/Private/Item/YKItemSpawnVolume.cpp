// Fill out your copyright notice in the Description page of Project Settings.


#include "Item/YKItemSpawnVolume.h"
#include "Components/BoxComponent.h"
#include "Item/YKItemSpawnManager.h"
#include "EngineUtils.h"
#include "Core/Steal/YKStealGameMode.h"
#include "Item/YKBaseItem.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Item/YKItemSpawnLocationModifier.h"

// Sets default values
AYKItemSpawnVolume::AYKItemSpawnVolume()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

    SpawnCollision = CreateDefaultSubobject<UBoxComponent>(
        TEXT("SpawnCollision")
    );

    SetRootComponent(SpawnCollision);

    SpawnCollision->SetBoxExtent(FVector(300.0f, 300.0f, 150.0f));

    SpawnCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

}

// Called when the game starts or when spawned
void AYKItemSpawnVolume::BeginPlay()
{
	Super::BeginPlay();
	
}

//반드시 1개 생성이라 필요없음
//void AYKItemSpawnVolume::FindSpawnManager()
//{
//
//    if (!HasAuthority())
//    {
//        return;
//    }
//    AYKStealGameMode* GameMode =
//        GetWorld()->GetAuthGameMode<AYKStealGameMode>();
//
//    if (!IsValid(GameMode))
//    {
//        UE_LOG(LogTemp, Error,
//            TEXT("StealGameMode is missing."));
//        return;
//    }
//
//    SpawnManager = GameMode->GetItemSpawnManager();
//
//    if (!IsValid(SpawnManager))
//    {
//        UE_LOG(LogTemp, Error,
//            TEXT("ItemSpawnManager is missing."));
//        return;
//    }
//
//    UE_LOG(LogTemp, Log,
//        TEXT("SpawnVolume connected to ItemSpawnManager."));
//}

// Called every frame
void AYKItemSpawnVolume::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void AYKItemSpawnVolume::SpawnInitialItems(
    AYKItemSpawnManager* InSpawnManager,
    EYKPhase CurrentPhase)
{
    // 서버에서만 실행
    if (!HasAuthority())
    {
        return;
    }

    if (bHasSpawnedInitialItems || SpawnPhase != CurrentPhase)
    {
        return;
    }

    // 유효성 검사
    if (!IsValid(InSpawnManager) || !IsValid(SpawnCollision))
    {
        UE_LOG(LogTemp, Error,
            TEXT("SpawnVolume: Invalid Manager or SpawnCollision."));
        return;
    }

    if (ItemClasses.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SpawnVolume: ItemClasses is empty."));
        return;
    }

    if (MinSpawnCount < 0 || MaxSpawnCount < MinSpawnCount)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SpawnVolume: Invalid spawn count range."));
        return;
    }

    // 스폰 관리자 저장
    SpawnManager = InSpawnManager;

    bHasSpawnedInitialItems = true;

    // 랜덤 스폰 개수 결정
    const int32 RandomSpawnCount = FMath::RandRange(
        MinSpawnCount,
        MaxSpawnCount
    );

    UE_LOG(LogTemp, Log,
        TEXT("SpawnVolume: Attempting to spawn %d items."),
        RandomSpawnCount);

    for (int32 i = 0; i < RandomSpawnCount; ++i)
    {
        // 랜덤 아이템 클래스 선택
        const int32 RandomClassIndex = FMath::RandRange(
            0,
            ItemClasses.Num() - 1
        );

        TSubclassOf<AYKBaseItem> SelectedItemClass =
            ItemClasses[RandomClassIndex];

        if (!SelectedItemClass)
        {
            continue;
        }

        AYKBaseItem* SpawnedItem =
            SpawnSingleItem(SelectedItemClass);

        if (!IsValid(SpawnedItem))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("SpawnVolume: Failed to spawn %s."),
                *SelectedItemClass->GetName());

            continue;
        }
    }
}

// 아이템 하나 생성
AYKBaseItem* AYKItemSpawnVolume::SpawnSingleItem(
    TSubclassOf<AYKBaseItem> ItemClass,
    bool bIgnoreSpawnLimit)
{
    if (!HasAuthority())
    {
        return nullptr;
    }

    if (!IsValid(SpawnManager) ||
        !IsValid(SpawnCollision) ||
        !ItemClass)
    {
        return nullptr;
    }

    // Box 영역 크기
    const FVector Extent =
        SpawnCollision->GetUnscaledBoxExtent();

    // Box Transform
    const FTransform BoxTransform =
        SpawnCollision->GetComponentTransform();

    // 바닥 탐색 충돌 설정
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(this);

    // LocationModifier 수집
    TArray<AYKItemSpawnLocationModifier*> LocationModifiers;

    for (TActorIterator<AYKItemSpawnLocationModifier> It(GetWorld());
        It;
        ++It)
    {
        LocationModifiers.Add(*It);
    }

    // Box 내부 랜덤 X, Y 좌표 계산
    const FVector LocalOffset(
        FMath::FRandRange(-Extent.X, Extent.X),
        FMath::FRandRange(-Extent.Y, Extent.Y),
        Extent.Z
    );

    // 월드 좌표 변환
    const FVector TraceStart =
        BoxTransform.TransformPosition(LocalOffset)
        + FVector(0.0f, 0.0f, 50.0f);

    // 월드 Z축 아래 방향으로 탐색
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

    // 바닥을 찾지 못하면 생성하지 않음
    if (!bHitFloor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SpawnVolume: Floor not found."));

        return nullptr;
    }

    // Modifier 영역 검사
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

    // 바닥 충돌 위치에 아이템 생성
    const FTransform SpawnTransform(
        FRotator::ZeroRotator,
        HitResult.ImpactPoint
    );

    AYKBaseItem* SpawnedItem =
        SpawnManager->TrySpawnItem(
            ItemClass,
            SpawnTransform,
            bIgnoreSpawnLimit
        );

    if (!IsValid(SpawnedItem))
    {
        return nullptr;
    }

    // 스폰 성공 알림
    OnItemSpawned(SpawnedItem);

    // Static Mesh 유효성 검사
    if (!IsValid(SpawnedItem->ItemMesh) ||
        !SpawnedItem->ItemMesh->GetStaticMesh())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SpawnVolume: Item Mesh is invalid: %s"),
            *ItemClass->GetName());

        return SpawnedItem;
    }

    // Static Mesh 월드 바운딩 박스 계산
    const FBox MeshBounds =
        SpawnedItem->ItemMesh->Bounds.GetBox();

    if (!MeshBounds.IsValid)
    {
        return SpawnedItem;
    }

    // 메시 최하단을 바닥에 맞추기 위한 Z 보정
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

    UE_LOG(LogTemp, Log,
        TEXT("SpawnVolume: Item spawned: %s"),
        *ItemClass->GetName());

    return SpawnedItem;
}


// 아이템 생성 성공 시 호출되는 기본 함수
void AYKItemSpawnVolume::OnItemSpawned(AYKBaseItem* SpawnedItem)
{
}