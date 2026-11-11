// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "YKAnimInstance.generated.h"

//캐릭터의 이동 결과를 읽어 AnimBP의 상태 전환과 BlendSpace에 전달함
UCLASS()
class YOINK_API UYKAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	//게임 스레드에서 매 갱신마다 소유 캐릭터의 이동 상태를 읽음
	virtual void NativeUpdateAnimation(float InDeltaSeconds) override;

private:
	//월드 기준 실제 속도. Z 성분으로 점프 상승과 단순 낙하를 구분함. 단위는 cm/s
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	FVector Velocity = FVector::ZeroVector;

	//점프의 수직 속도를 제외한 수평 이동 속도임. 단위는 cm/s
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	float GroundSpeed = 0.0f;

	//질주 중 이동 모션의 재생 속도를 애니메이션 BP 기본값에서 조절함
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.01"))
	float SprintPlayRate = 1.5f;

	//이동 BlendSpace에 전달하는 현재 재생 배율
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	float LocomotionPlayRate = 1.0f;

	//미세한 잔여 속도를 정지로 처리하기 위한 기준임. 단위는 cm/s
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true", ClampMin = "0.0", Units = "cm/s"))
	float MovementThreshold = 3.0f;

	//수평 속도가 기준을 넘고 입력 기반 가속도가 있을 때 Idle에서 Move로 전환함
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	bool bShouldMove = false;

	//점프와 낙하 상태 연결에 사용함
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion", meta = (AllowPrivateAccess = "true"))
	bool bIsInAir = false;
};
