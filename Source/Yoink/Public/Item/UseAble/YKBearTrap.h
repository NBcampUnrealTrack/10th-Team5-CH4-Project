#pragma once

#include "CoreMinimal.h"
#include "Item/UseAble/YKFloorTrap.h"
#include "YKBearTrap.generated.h"

//곰덫임. 밟은 상대 팀 플레이어를 3초 동안 제자리에 묶음. 묶인 동안에도 공격·줍기는 됨
UCLASS(Blueprintable)
class YOINK_API AYKBearTrap : public AYKFloorTrap
{
	GENERATED_BODY()

public:
	AYKBearTrap();
};
