#pragma once

#include "CoreMinimal.h"

class AYKBaseItem;

namespace YKItemPhysics
{
	//내려놓은 아이템이 바닥과 겹치지 않도록 띄우는 높이임. 단위는 cm
	inline constexpr float DropFloorClearance = 2.0f;

	//바닥에 닿은 뒤 물리를 끌 때까지 기다리는 시간임. 단위는 초임. 구르거나 밀려서 잠들지 않는 아이템도 이 시간 뒤에는 멈춤
	inline constexpr float DroppedItemStopDelay = 1.5f;

	//부딪힌 면이 이보다 위를 향해야 바닥으로 봄. 약 45도 경사까지임. 벽에 맞은 것은 세지 않음
	inline constexpr float FloorNormalMinZ = 0.7f;

	YOINK_API bool StartSimulation(AYKBaseItem* Item);
	YOINK_API void CheckForRest(AYKBaseItem* Item);
	//첫 바닥 접촉에서 한 번 예약하고, 착지 뒤 1.5초가 지나도 공중이면 물리를 유지함
	YOINK_API void StopAfterLanding(AYKBaseItem* Item);
	YOINK_API bool ApplyImpulse(AYKBaseItem* Item, const FVector& VelocityChange);
}
