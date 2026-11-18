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
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void PlaySprungVisual() override;

	//윗턱임. 피벗이 경첩 축에 있어서 X축으로 돌리면 닫힘
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UStaticMeshComponent> JawMesh;

private:
	//닫히기 시작한 뒤 지난 시간임
	float CloseElapsed = 0.0f;
};
