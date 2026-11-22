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

	//서버에서 빙의할 때 경찰 캐릭터의 시야 거리와 좌우 각도로 맞춤
	void SetSight(float SightRadius, float SightAngle);

	//상태이상 중이면 쫓지 않음
	static bool CanTarget(const AActor* Actor);

	//플레이어 한 명은 경찰 한 명만 쫓음. 같은 대상을 쫓는 다른 경찰이 나보다 대상에 가까우면 그 경찰이 맡음
	bool IsTargetedByCloserPolice(const AActor* Actor) const;

	float GetDetectionRadius() const { return DetectionRadius; }

private:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void Tick(float DeltaSeconds) override;

	//이동 중 앞의 아이템을 확인하는 간격을 셈
	float MoveSampleElapsed = 0.0f;


	//길찾기가 실패하면 경찰·대상 위치를 넓게 NavMesh에 맞춰 다시 찾음. 창틀처럼 NavMesh 밖에 있는 대상도 밑까지 가서 공격하게 함
	virtual void FindPathForMoveRequest(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const override;

	//Blackboard가 연결된 경찰 행동 트리임
	UPROPERTY(EditDefaultsOnly, Category = "Police|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	//시야 밖이어도 이 거리 안이면 추격을 시작함. 벽 너머도 감지하므로 짧게 둠. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float DetectionRadius = 300.0f;
};
