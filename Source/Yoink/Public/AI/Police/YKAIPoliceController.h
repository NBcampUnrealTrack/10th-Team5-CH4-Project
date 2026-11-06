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

	//시야 안이거나 DetectionRadius 안인 플레이어 중 가장 가까운 대상을 찾음. 없으면 nullptr임
	AActor* FindNearestDetectedPlayer() const;

private:
	virtual void OnPossess(APawn* InPawn) override;

	//Blackboard가 연결된 경찰 행동 트리임
	UPROPERTY(EditDefaultsOnly, Category = "Police|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;

	//시야 밖이어도 이 거리 안이면 추격을 시작함. 벽 너머도 감지하므로 짧게 둠. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float DetectionRadius = 300.0f;
};
