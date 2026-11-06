#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Services/BTService_BlackboardBase.h"
#include "YKAIBTServicePoliceFindTarget.generated.h"

//노드는 여러 경찰이 공유하므로 경찰별 시간은 노드 메모리에 둠
struct FYKAIBTServicePoliceFindTargetMemory
{
	float HiddenTime = 0.0f;
};

//시야와 거리로 플레이어를 찾아 Blackboard 키에 고정하는 Service임
UCLASS()
class YOINK_API UYKAIBTServicePoliceFindTarget : public UBTService_BlackboardBase
{
	GENERATED_BODY()

public:
	UYKAIBTServicePoliceFindTarget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

private:
	AActor* FindNewTarget(const APawn& ControlledPawn, const TArray<AActor*>& SeenActors) const;

	//시야 밖이어도 이 거리 안이면 추격을 시작함. 벽 너머도 감지하므로 짧게 둠. 단위는 cm임
	UPROPERTY(EditAnywhere, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float DetectionRadius = 300.0f;

	//이 거리 밖이면서 시야 밖이어야 숨은 시간이 쌓임. DetectionRadius보다 길어야 함. 단위는 cm임
	UPROPERTY(EditAnywhere, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float ReleaseDistance = 1500.0f;

	//숨은 상태가 이 시간만큼 이어지면 대상을 해제함. 단위는 초임
	UPROPERTY(EditAnywhere, Category = "Police|Target", meta = (ClampMin = "0.0"))
	float HiddenTimeToRelease = 3.0f;
};
