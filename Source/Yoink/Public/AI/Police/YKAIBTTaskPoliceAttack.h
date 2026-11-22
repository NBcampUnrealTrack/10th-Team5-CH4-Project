#pragma once

#include "CoreMinimal.h"
#include "AI/Base/YKAIBTTaskAttack.h"
#include "YKAIBTTaskPoliceAttack.generated.h"

//경찰봉 공격 Task임. 맞은 플레이어를 경찰 반대쪽으로 날림
UCLASS()
class YOINK_API UYKAIBTTaskPoliceAttack : public UYKAIBTTaskAttack
{
	GENERATED_BODY()

public:
	UYKAIBTTaskPoliceAttack(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	//판정과 날리는 힘은 경찰 캐릭터의 공격 판정 박스가 맡음
	virtual bool BeginAttack(APawn& AttackerPawn, AActor& TargetActor) override;
	virtual bool IsAttacking(const APawn& AttackerPawn) const override;
};
