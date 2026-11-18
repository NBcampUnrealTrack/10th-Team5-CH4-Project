#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "YKAIPoliceController.generated.h"

class UBehaviorTree;

//경찰 Pawn을 조종하고 서버에서 Behavior Tree를 시작하는 AIController임
UCLASS()
class YOINK_API AYKAIPoliceController : public AAIController
{
	GENERATED_BODY()

public:
	AYKAIPoliceController();

	//시야 안이거나 소리가 들리거나 DetectionRadius 안인 플레이어 중 가장 가까운 대상을 찾음. 없으면 nullptr임
	AActor* FindNearestDetectedPlayer() const;

	//서버에서 낮밤이 바뀔 때 시야 거리와 좌우 각도를 바꿈
	void SetSight(float SightRadius, float SightAngle);

	//상태이상 중이면 쫓지 않음
	static bool CanTarget(const AActor* Actor);

	float GetDetectionRadius() const { return DetectionRadius; }

	bool IsReturningToNavigation() const { return bReturningToNavigation; }
	bool IsNavigationLocationAllowed(const FVector& FeetLocation) const;
	bool IsNavigationSegmentAllowed(const FVector& FeetStart, const FVector& FeetEnd) const;

private:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaSeconds) override;

	//금지 구역 안에서는 추격보다 NavMesh 복귀를 먼저 처리함
	bool UpdateNavigationRecovery(float DeltaSeconds);
	bool FindNavigationReturnTarget(FVector& OutTarget) const;
	bool CanWalkBackToNavigation(const FVector& FeetTarget) const;
	bool ProjectAllowedNavigation(const FVector& Location, const FVector& Extent, FNavLocation& OutLocation) const;
	FSharedConstNavQueryFilter GetPoliceNavigationFilter(const ANavigationData& NavData) const;
	void FinishNavigationRecovery(bool bStopMovement = true);

	bool bReturningToNavigation = false;
	bool bPausedNavigationLogic = false;
	float NavigationCheckElapsed = 0.0f;
	FVector NavigationReturnTarget = FAISystem::InvalidLocation;
	FVector LastValidNavigationLocation = FAISystem::InvalidLocation;

	//이동 요청은 유지된 채 실제 위치가 멈췄는지 비교함
	float MoveSampleElapsed = 0.0f;
	FVector LastMoveSampleLocation = FVector::ZeroVector;

	//아이템을 치울 때 멈춘 이동 요청만 끝난 뒤에 이어감
	FAIRequestID ItemPushMoveRequestId;

	//길찾기가 실패하면 경찰·대상 위치를 넓게 NavMesh에 맞춰 다시 찾음. 창틀처럼 NavMesh 밖에 있는 대상도 밑까지 가서 공격하게 함
	virtual void FindPathForMoveRequest(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const override;

	//플레이어 한 명을 경찰 여러 명이 쫓지 않게 다른 경찰의 대상을 확인함
	bool IsTargetedByOtherPolice(const AActor* Actor) const;

	//Blackboard가 연결된 경찰 행동 트리임
	UPROPERTY(EditDefaultsOnly, Category = "Police|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	//시야 밖이어도 이 거리 안이면 추격을 시작함. 벽 너머도 감지하므로 짧게 둠. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float DetectionRadius = 300.0f;
};
