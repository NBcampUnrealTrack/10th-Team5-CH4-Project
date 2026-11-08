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
	virtual void BeginAttack(APawn& AttackerPawn) override;
	virtual bool PerformAttack(APawn& AttackerPawn, AActor& TargetActor) override;

private:
	//시험용 값임. 무기 등급 중간 기준이고 클수록 멀리 날아감
	UPROPERTY(EditAnywhere, Category = "Police|Attack", meta = (ClampMin = "0.0"))
	float Damage = 50.0f;
};
