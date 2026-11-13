#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKMimicDancer.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;

//정체가 드러난 미믹임. 스턴 걸린 플레이어 주위를 돌며 춤추다가 정해진 시간 뒤 사라짐
UCLASS(Abstract, Blueprintable)
class YOINK_API AYKMimicDancer : public AActor
{
	GENERATED_BODY()

public:
	AYKMimicDancer();

	//서버에서 호출함. 대상 주위를 돌기 시작하고 DanceDuration 뒤 사라짐
	void StartDance(AActor* Target);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//도는 위치는 기기마다 계산해서 위치 복제 없이도 부드럽게 보임
	virtual void Tick(float DeltaTime) override;

	//Meshy로 만든 미믹 메시를 BP에서 넣음
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mimic")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	//반복 재생할 춤 애니메이션임. 비어 있으면 도는 움직임만 보임
	UPROPERTY(EditDefaultsOnly, Category = "Mimic")
	TObjectPtr<UAnimSequence> DanceAnimation;

	//시험용 값임. 춤추다 사라지기까지 걸리는 시간임. 단위는 초임
	UPROPERTY(EditDefaultsOnly, Category = "Mimic", meta = (ClampMin = "0.1"))
	float DanceDuration = 3.0f;

	//시험용 값임. 대상 중심에서 떨어진 거리임. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Mimic", meta = (ClampMin = "0.0"))
	float OrbitRadius = 120.0f;

	//시험용 값임. 1초에 도는 각도임. 단위는 도임
	UPROPERTY(EditDefaultsOnly, Category = "Mimic")
	float OrbitDegreesPerSecond = 180.0f;

	//시험용 값임. 위아래로 통통 튀는 높이임. 단위는 cm임
	UPROPERTY(EditDefaultsOnly, Category = "Mimic", meta = (ClampMin = "0.0"))
	float HopHeight = 30.0f;

private:
	//주위를 돌 대상임. 클라이언트도 같은 대상을 알아야 직접 위치를 계산함
	UPROPERTY(Replicated)
	TObjectPtr<AActor> DanceTarget;

	//기기마다 춤을 시작한 뒤 지난 시간임
	float DanceElapsed = 0.0f;
};
