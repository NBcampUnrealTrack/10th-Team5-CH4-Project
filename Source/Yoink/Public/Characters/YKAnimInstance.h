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

	//벽에 붙어 미끄러져 내려가는 중. 매달리기 대기 자세를 같이 씀
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Wall", meta = (AllowPrivateAccess = "true"))
	bool bIsWallSliding = false;

	//턱에 매달려 있음(모서리 도는 중 포함)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Wall", meta = (AllowPrivateAccess = "true"))
	bool bIsLedgeHanging = false;

	//매달린 채 위로 올라가는 중
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Wall", meta = (AllowPrivateAccess = "true"))
	bool bIsLedgeClimbing = false;

	//매달리기는 캐릭터 기준 옆 속도 비율. 벽 미끄러짐은 부호로 좌우를 고르고 절댓값(0~1)으로 한 손 자세를 섞는다.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Wall", meta = (AllowPrivateAccess = "true"))
	float ShimmyDirection = 0.0f;

	//매달리기·올라가기를 좌우 어느 버전으로 재생할지. 벽에 붙을 때마다 무작위로 정함(화면마다 다를 수 있는 겉모습 값)
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Wall", meta = (AllowPrivateAccess = "true"))
	bool bWallMirror = false;

	//옆 이동 속도가 이 값이면 ShimmyDirection이 1이 됨. 이동 컴포넌트 LedgeShimmySpeed 기본값과 같게 둠. 단위는 cm/s
	UPROPERTY(EditDefaultsOnly, Category = "Wall", meta = (ClampMin = "1.0"))
	float ShimmyFullSpeed = 80.0f;

	//직전 갱신에서 벽에 붙어 있었는지. 새로 붙는 순간 좌우를 다시 고름
	bool bWasOnWall = false;
};
