#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKSoundComponent.generated.h"

//서버에서 AI가 들을 수 있는 소리를 내는 컴포넌트임
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKSoundComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	//서버에서 호출함. Range는 소리가 닿는 거리이고 단위는 cm임
	void ReportSound(float Range);

private:
	virtual void BeginPlay() override;

	//땅에서 움직이는 동안 걷기·달리기에 맞는 발소리를 냄
	void ReportFootstep();

	//시험용 값임. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Sound", meta = (ClampMin = "0.0"))
	float WalkSoundRange = 500.0f;

	//시험용 값임. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Sound", meta = (ClampMin = "0.0"))
	float SprintSoundRange = 1000.0f;

	FTimerHandle FootstepTimer;
};
