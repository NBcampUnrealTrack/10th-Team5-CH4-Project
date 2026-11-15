#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YKAICharacter.generated.h"

//AI 캐릭터들이 공통으로 상속하는 베이스임
UCLASS(Abstract)
class YOINK_API AYKAICharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AYKAICharacter();
};
