#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "YKAIPoliceAnimInstance.generated.h"

//경찰 AnimBP의 부모임. 이동·둘러보기 상태를 읽어 AnimBP가 대기·달리기·둘러보기 모션을 고르게 함
//공격은 캐릭터가 몽타주로 슬롯 위에 덮어 틂
UCLASS()
class YOINK_API UYKAIPoliceAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	//게임 스레드에서 매 갱신마다 경찰의 이동·둘러보기 상태를 읽음
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	//시험용 값임. 이보다 느리면 멈춘 걸로 봄. 단위는 cm/s
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MovementThreshold = 10.0f;

	//달리기 모션으로 바꿀지임. 클라이언트에도 복제되는 속도로 판단함
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	bool bShouldMove = false;

	//주변 살피기 Task 중인지임. 서버에서 복제된 값을 읽음
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	bool bIsLookingAround = false;
};
