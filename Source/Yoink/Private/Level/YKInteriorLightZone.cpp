#include "Level/YKInteriorLightZone.h"

#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

// [준비] 영역은 서버에도 존재하며, 밖에 있는 플레이어에게도 점등 상태를 전달합니다.
AYKInteriorLightZone::AYKInteriorLightZone()
{
    bReplicates = true;
    // 거리로 이 액터의 복제가 생략되지 않도록 합니다. 외부에서도 점등이 보여야 하기 때문입니다.
    bAlwaysRelevant = true;
    // 레벨에 고정된 영역이므로 위치를 계속 네트워크로 보낼 필요는 없습니다.
    SetReplicateMovement(false);
    // 매 프레임 실행은 밝기 전환 중에만 켭니다. 서버의 위치 검사는 별도 타이머가 담당합니다.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    InteriorBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("InteriorBounds"));
    SetRootComponent(InteriorBounds);
    InteriorBounds->SetBoxExtent(FVector(500.0, 500.0, 250.0));
    // 박스는 공간 범위를 나타냅니다. 충돌·겹침 이벤트 없이 플레이어 좌표를 직접 비교합니다.
    // 따라서 플레이어/카메라의 이동과 경찰 AI의 NavMesh에 장애물을 추가하지 않습니다.
    InteriorBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InteriorBounds->SetGenerateOverlapEvents(false);
    InteriorBounds->SetCanEverAffectNavigation(false);
    InteriorBounds->SetHiddenInGame(true);
}

// [시작] 각 화면의 광원·발광 재질을 준비하고, 서버에서만 재실 여부 검사를 시작합니다.
void AYKInteriorLightZone::BeginPlay()
{
    Super::BeginPlay();
    // 화면을 그리지 않는 데디케이티드 서버는 아래 광원·재질 표현 작업을 생략합니다.
    if (GetNetMode() != NM_DedicatedServer)
    {
        // 비어 있는 참조도 nullptr로 남겨 원래 강도 배열과 인덱스가 어긋나지 않게 합니다.
        for (AActor* LightActor : LightActors)
        {
            CachedLights.Add(IsValid(LightActor) ? LightActor->FindComponentByClass<ULightComponent>() : nullptr);
        }
        // 공유 재질을 직접 수정하지 않도록 등기구마다 동적 재질 인스턴스를 만듭니다.
        for (AActor* Fixture : FixtureActors)
        {
            if (!IsValid(Fixture)) continue;
            TInlineComponentArray<UMeshComponent*> Meshes(Fixture);
            for (UMeshComponent* Mesh : Meshes)
            {
                for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
                {
                    if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(Slot))
                    {
                        FixtureMaterials.Add(Material);
                    }
                }
            }
        }
        // 시작 시점의 점등 상태에 맞춰 초기 밝기를 적용합니다.
        // 이미 켜진 상태를 전달받고 시작한 클라이언트도 그 상태로 표시할 수 있습니다.
        CurrentMultiplier = bOccupied ? 1.0f : UnoccupiedMultiplier;
        TargetMultiplier = CurrentMultiplier;
        ApplyMultiplier(CurrentMultiplier);
    }
    if (HasAuthority())
    {
        // 서버가 시작 즉시 한 번 검사한 뒤 0.15초마다 반복합니다.
        // 현재 Controller와 Pawn을 다시 읽으므로 초기 입장, 소유 캐릭터 변경, 순간이동,
        // 연결 종료도 다음 검사에 반영됩니다. 캐릭터의 겹침 이벤트 설정에는 의존하지 않습니다.
        RefreshOccupancy();
        GetWorldTimerManager().SetTimer(OccupancyTimer, this,
            &AYKInteriorLightZone::RefreshOccupancy, 0.15f, true);
    }
}

// [종료] 영역이 사라지거나 맵을 나갈 때 반복 검사를 정리합니다.
void AYKInteriorLightZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(OccupancyTimer);
    Super::EndPlay(EndPlayReason);
}

// [서버 판정] 인원수를 누적하지 않고 현재 안에 있는 사람이 있는지 매번 다시 확인합니다.
// 따라서 여러 명 중 한 명만 나가도 나머지가 안에 있으면 계속 켜집니다.
void AYKInteriorLightZone::RefreshOccupancy()
{
    if (!HasAuthority()) return;
    bool bPlayerInside = false;
    const FTransform BoundsTransform = InteriorBounds->GetComponentTransform();
    // 켜진 동안은 판정 범위를 각 방향으로 12만큼 넓혀 문턱에서 반복 점멸하는 것을 줄입니다.
    // 박스의 로컬 단위 기준이므로 액터 배율이 1이면 12cm입니다.
    const FVector Extent = InteriorBounds->GetUnscaledBoxExtent() + FVector(bOccupied ? 12.0 : 0.0);
    const FBox Bounds(-Extent, Extent);
    // PlayerController가 실제로 소유한 Pawn만 확인합니다. AIController의 경찰 Pawn은 제외됩니다.
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Controller = It->Get();
        const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
        // 월드 좌표를 박스 기준의 로컬 좌표로 바꾸어 회전·크기가 있는 영역에서도 비교합니다.
        // 캐릭터 전체 충돌체가 아니라 Pawn의 중심 위치가 범위 안인지 확인합니다.
        if (IsValid(Pawn) && !Pawn->IsActorBeingDestroyed() && Pawn->IsPlayerControlled()
            && Bounds.IsInsideOrOn(BoundsTransform.InverseTransformPosition(Pawn->GetActorLocation())))
        {
            // 한 명만 찾아도 점등 조건을 만족하므로 더 검사할 필요가 없습니다.
            bPlayerInside = true;
            break;
        }
    }
    // 누군가 돌아오면 퇴장 대기를 취소합니다. 처음 빈 순간의 시각만 기록해 대기 시간을 잽니다.
    const double Now = GetWorld()->GetTimeSeconds();
    if (bPlayerInside) EmptySince = -1.0;
    else if (EmptySince < 0.0) EmptySince = Now;
    // 사람이 있거나, 켜져 있던 방의 퇴장 대기 시간이 아직 남았으면 점등을 유지합니다.
    const bool bNewOccupied = bPlayerInside || (bOccupied && Now - EmptySince < SwitchOffDelay);
    if (bOccupied != bNewOccupied)
    {
        bOccupied = bNewOccupied;
        // 리슨 서버의 호스트 화면은 직접 갱신합니다. 다른 클라이언트는 OnRep에서 갱신합니다.
        UpdateFadeTarget();
        // 변경이 생겼을 때 다음 네트워크 갱신을 앞당깁니다. 프레임별 밝기 수치를 계속 보내지는 않습니다.
        ForceNetUpdate();
    }
}

// [클라이언트 수신] 서버가 보낸 bOccupied 변경을 받으면 해당 화면의 목표 밝기를 바꿉니다.
void AYKInteriorLightZone::OnRep_Occupied()
{
    UpdateFadeTarget();
}

// [목표 설정] 켜짐은 1.0(원래 강도), 꺼짐은 UnoccupiedMultiplier(기본 0.08)입니다.
void AYKInteriorLightZone::UpdateFadeTarget()
{
    if (GetNetMode() == NM_DedicatedServer) return;
    TargetMultiplier = bOccupied ? 1.0f : UnoccupiedMultiplier;
    SetActorTickEnabled(true);
}

// [부드러운 전환] 각 화면에서 경과 시간만큼 밝기를 일정한 속도로 목표에 접근시킵니다.
void AYKInteriorLightZone::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // 전체 밝기 차이 ÷ 전환 시간 = 초당 바꿀 배율입니다.
    // FadeSeconds가 0에 가까우면 큰 속도를 사용해 빠르게 전환하고 0으로 나누기를 피합니다.
    const float Speed = FadeSeconds <= KINDA_SMALL_NUMBER ? 100000.0f : (1.0f - UnoccupiedMultiplier) / FadeSeconds;
    CurrentMultiplier = FMath::FInterpConstantTo(CurrentMultiplier, TargetMultiplier, DeltaSeconds, Speed);
    ApplyMultiplier(CurrentMultiplier);
    // 목표에 도달하면 매 프레임 계산을 멈춥니다. 다음 점등 상태 변경 시 다시 켭니다.
    if (FMath::IsNearlyEqual(CurrentMultiplier, TargetMultiplier)) SetActorTickEnabled(false);
}

// [화면 적용] 주변을 비추는 광원과 등기구 자체의 빛나는 표면을 같은 배율로 조절합니다.
void AYKInteriorLightZone::ApplyMultiplier(float Multiplier)
{
    for (int32 Index = 0; Index < CachedLights.Num(); ++Index)
    {
        if (IsValid(CachedLights[Index]) && OccupiedIntensities.IsValidIndex(Index))
        {
            // 반드시 저장해 둔 원래 강도를 기준으로 계산합니다. 현재 강도에 반복 곱하지 않습니다.
            CachedLights[Index]->SetIntensity(OccupiedIntensities[Index] * Multiplier);
        }
    }
    // 재질에서는 기존 발광 결과에 InteriorLightLevel을 곱하도록 구성되어 있습니다.
    // 이 매개변수가 없는 재질 슬롯은 이 호출로 발광이 바뀌지 않습니다.
    for (UMaterialInstanceDynamic* Material : FixtureMaterials)
    {
        if (IsValid(Material)) Material->SetScalarParameterValue(TEXT("InteriorLightLevel"), Multiplier);
    }
}

// [네트워크 등록] 점등 여부 하나를 복제하고, 부드러운 밝기 변화는 각 클라이언트가 계산합니다.
void AYKInteriorLightZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AYKInteriorLightZone, bOccupied);
}
