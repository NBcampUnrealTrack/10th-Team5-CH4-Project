#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "YKMeleeHitBoxComponent.generated.h"

//박스에 걸린 대상을 알림. 같은 대상이 여러 번 올 수 있어서 받는 쪽에서 한 번만 맞히게 거름
DECLARE_MULTICAST_DELEGATE_OneParam(FYKMeleeHitSignature, AActor*);

//근접 판정 박스임. 플레이어 무기와 경찰 주먹이 같이 씀
//겹침 이벤트는 프레임마다 그 자리만 봐서 빠른 휘두르기가 대상을 건너뛸 수 있음
//그래서 판정 중에는 지난 프레임 위치에서 지금 위치까지 같은 박스로 훑음
UCLASS(ClassGroup = (Yoink), meta = (BlueprintSpawnableComponent))
class YOINK_API UYKMeleeHitBoxComponent : public UBoxComponent
{
	GENERATED_BODY()

public:
	UYKMeleeHitBoxComponent();

	//서버에서 판정을 켬. 켜는 순간 박스 안에 있는 대상부터 확인함
	void BeginHitTrace();

	//판정을 끔
	void EndHitTrace();

	//판정이 켜져 있는지임
	bool IsHitTracing() const;

	FYKMeleeHitSignature OnMeleeHit;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	//Start에서 지금 박스 위치까지 훑어서 걸린 대상을 알림
	void TraceFrom(const FVector& Start);

	//지난 프레임의 박스 위치임
	FVector LastTraceLocation = FVector::ZeroVector;
};
