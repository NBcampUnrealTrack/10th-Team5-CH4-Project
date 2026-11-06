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
	virtual bool PerformAttack(APawn& AttackerPawn, AActor& TargetActor) override;

private:
	//시험용 수평 넉백 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, Category = "Police|Attack", meta = (ClampMin = "0.0"))
	float KnockbackSpeed = 1200.0f;

	//시험용 수직 넉백 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, Category = "Police|Attack", meta = (ClampMin = "0.0"))
	float KnockbackUpSpeed = 300.0f;
};
