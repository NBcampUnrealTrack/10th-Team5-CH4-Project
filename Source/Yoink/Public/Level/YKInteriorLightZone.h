#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKInteriorLightZone.generated.h"

class UBoxComponent;
class ULightComponent;
class UMaterialInstanceDynamic;

/**
 * 건물 한 채의 실내등을 관리하는 조명 스위치입니다.
 * ① 서버가 박스 안의 플레이어를 확인합니다.
 * ② 한 명이라도 있으면 점등 상태(bOccupied)를 모든 클라이언트에 전달합니다.
 * ③ 각 화면에서 실제 광원과 등기구의 발광 재질을 함께 서서히 밝힙니다.
 * ④ 마지막 플레이어가 나가면 잠시 기다린 뒤 다시 희미하게 낮춥니다.
 * 기존 캐릭터·AI의 코드를 수정하지 않고, 레벨에 배치한 조명들을 참조합니다.
 */
UCLASS()
class YOINK_API AYKInteriorLightZone : public AActor
{
    GENERATED_BODY()
public:
    AYKInteriorLightZone();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // 건물 내부의 감지 범위입니다. 좌표 비교에 사용하며 이동·카메라·NavMesh를 막지 않습니다.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interior lighting")
    TObjectPtr<UBoxComponent> InteriorBounds;

    // 이 건물에서 제어할 실제 광원 액터 목록입니다.
    // 아래 OccupiedIntensities와 같은 순서로 넣습니다: LightActors[0] ↔ OccupiedIntensities[0].
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting")
    TArray<TObjectPtr<AActor>> LightActors;

    // 각 광원의 원래 점등 강도입니다. 현재 어두워진 값을 다시 저장하면 밝기가 계속 줄어듭니다.
    // 계산 예: 원래 강도 605 × 빈 방 배율 0.08 = 48.4, 점등 배율 1.0 = 605.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting")
    TArray<float> OccupiedIntensities;

    // 등기구의 빛나는 면 등, 발광도 함께 바꿀 메시 액터 목록입니다.
    // 재질에 InteriorLightLevel이라는 Scalar Parameter가 있어야 발광 강도가 함께 변합니다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting")
    TArray<TObjectPtr<AActor>> FixtureActors;

    // 빈 방의 광원·발광 강도 배율입니다. 0.08은 원래 수치의 8%이며 체감 밝기의 비율은 아닙니다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting", meta=(ClampMin="0.0", ClampMax="1.0"))
    float UnoccupiedMultiplier = 0.08f;

    // 빈 방 밝기와 최대 밝기 사이를 끝까지 전환하는 데 걸리는 시간(초)입니다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting", meta=(ClampMin="0.0"))
    float FadeSeconds = 0.65f;

    // 마지막 플레이어가 나간 뒤 어두워지기 시작할 때까지 기다리는 시간(초)입니다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Interior lighting", meta=(ClampMin="0.0"))
    float SwitchOffDelay = 1.25f;

    // 서버가 결정해 모든 클라이언트에 복제하는 점등 상태입니다.
    // true: 플레이어가 안에 있거나 퇴장 후 대기 중. false: 빈 방 밝기로 낮출 상태.
    // 클라이언트가 이 값의 변경을 받으면 OnRep_Occupied가 호출됩니다.
    UPROPERTY(ReplicatedUsing=OnRep_Occupied, VisibleInstanceOnly, BlueprintReadOnly, Category="Interior lighting")
    bool bOccupied = false;

    // 현재 화면에 적용 중인 밝기 배율을 확인하는 조회 함수입니다.
    UFUNCTION(BlueprintPure, Category="Interior lighting")
    float GetCurrentLightMultiplier() const { return CurrentMultiplier; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    // 클라이언트가 복제된 점등 상태를 받았을 때 목표 밝기를 갱신합니다.
    UFUNCTION()
    void OnRep_Occupied();
    // 서버 전용: 플레이어의 위치와 마지막 퇴장 시각으로 점등 여부를 판단합니다.
    void RefreshOccupancy();
    // 현재 배율을 실제 광원의 강도와 등기구 발광 재질에 함께 적용합니다.
    void ApplyMultiplier(float Multiplier);
    // 켜짐/꺼짐 상태에 맞는 목표 배율을 정하고 밝기 전환용 Tick을 시작합니다.
    void UpdateFadeTarget();

    // 시작할 때 찾아 둔 광원 컴포넌트입니다. 밝기를 바꿀 때마다 다시 찾지 않습니다.
    // Transient: 실행 중에만 사용하는 값이며 레벨 저장 데이터에는 포함하지 않습니다.
    UPROPERTY(Transient)
    TArray<TObjectPtr<ULightComponent>> CachedLights;
    // 실행 중 이 등기구에만 적용하는 재질 인스턴스입니다. 공유 원본 재질은 바꾸지 않습니다.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> FixtureMaterials;

    // 0.15초 간격의 서버 위치 검사 타이머입니다. EndPlay에서 정리합니다.
    FTimerHandle OccupancyTimer;
    // 방이 비기 시작한 게임 시각입니다. -1은 아직 퇴장 대기를 시작하지 않았다는 뜻입니다.
    double EmptySince = -1.0;
    // 현재 배율은 매 프레임 목표 배율 쪽으로 이동합니다. 두 값 모두 서버 판정과 별개인 화면 표현용입니다.
    float CurrentMultiplier = 0.08f;
    float TargetMultiplier = 0.08f;
};
