#pragma once

#include "CoreMinimal.h"
#include "Item/UseAble/YKFloorTrap.h"
#include "YKStickyTrap.generated.h"

//끈끈이 덫임. 밟은 상대 팀 플레이어를 3초 동안 느리게 함. 감속 배율은 기획에 없어서 임시로 50%임
UCLASS(Blueprintable)
class YOINK_API AYKStickyTrap : public AYKFloorTrap
{
	GENERATED_BODY()

public:
	AYKStickyTrap();
};
