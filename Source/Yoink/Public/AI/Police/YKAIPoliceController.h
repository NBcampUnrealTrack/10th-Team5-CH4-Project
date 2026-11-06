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

private:
	virtual void OnPossess(APawn* InPawn) override;

	//Blackboard가 연결된 경찰 행동 트리임
	UPROPERTY(EditDefaultsOnly, Category = "Police|AI")
	TObjectPtr<UBehaviorTree> BehaviorTreeAsset;
};
