#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKOcclusionComponent.generated.h"

class UMaterialParameterCollection;

//조작 중인 플레이어와 카메라 위치를 머티리얼로 넘겨 가린 벽을 뚫어 보이게 함
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKOcclusionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKOcclusionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	//벽 머티리얼들이 같이 읽는 위치값 묶음임
	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> OcclusionCollection;
};
