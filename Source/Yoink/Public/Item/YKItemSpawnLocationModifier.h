#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKItemSpawnLocationModifier.generated.h"

class UBoxComponent;

//금고처럼 아이템이 생기면 안 되는 곳에 놓는 상자임. 스폰 볼륨이 이 안에 아이템 자리를 뽑으면 가까운 옆면 밖으로 옮김
UCLASS()
class YOINK_API AYKItemSpawnLocationModifier : public AActor
{
	GENERATED_BODY()

public:
	AYKItemSpawnLocationModifier();

	//InOutPoint가 상자 안이면 가까운 옆면 밖으로 옮기고 true를 돌려줌
	bool PushOutside(FVector& InOutPoint) const;

private:
	//크기는 레벨에서 맞춤. 판정에만 쓰고 충돌은 끔
	UPROPERTY(VisibleAnywhere, Category = "Spawn")
	TObjectPtr<UBoxComponent> Area;
};
