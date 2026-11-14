#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "YKAIBTTaskLookAround.generated.h"

//AI마다 둘러보기 진행 상태를 따로 저장함
struct FYKAIBTTaskLookAroundMemory
{
	float ElapsedTime = 0.0f;
	float StartYaw = 0.0f;
};

//제자리에서 좌우로 고개를 돌려 주변을 살피는 BT Task임
UCLASS()
class YOINK_API UYKAIBTTaskLookAround : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UYKAIBTTaskLookAround(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	//다 살폈을 때와 감지·공격 등으로 끊겼을 때 모두 둘러보기 상태를 끔
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;

private:
	//AI 캐릭터의 둘러보기 상태를 바꿈. 클라이언트는 이 값으로 둘러보기 모션을 틂
	static void SetLookingAround(const UBehaviorTreeComponent& OwnerComp, bool bLookingAround);

	//시험용 값임. 왼쪽과 오른쪽을 한 번씩 보는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, Category = "Look Around", meta = (ClampMin = "0.1"))
	float LookDuration = 3.0f;

	//시험용 값임. 처음 방향에서 좌우로 돌아가는 최대 각도임. 단위는 도임
	UPROPERTY(EditAnywhere, Category = "Look Around", meta = (ClampMin = "0.0"))
	float LookAngle = 90.0f;
};
