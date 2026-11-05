#pragma once

#include "CoreMinimal.h"
#include "AI/Base/YKAICharacter.h"
#include "YKAIPoliceCharacter.generated.h"

class UYKAIPatrolComponent;

//순찰 컴포넌트를 가진 경찰 캐릭터임
UCLASS()
class YOINK_API AYKAIPoliceCharacter : public AYKAICharacter
{
	GENERATED_BODY()

public:
	AYKAIPoliceCharacter();

private:
	//레벨에 놓은 경찰마다 순찰 지점을 넣을 수 있게 UPROPERTY로 노출함
	UPROPERTY(VisibleAnywhere, Category = "Police|Patrol")
	TObjectPtr<UYKAIPatrolComponent> PatrolComponent;
};
