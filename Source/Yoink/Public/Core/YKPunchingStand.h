#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/YKDataTables.h"
#include "YKPunchingStand.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AYKPlayerCharacter;
class USoundBase;

//누리 서버: 로비 샌드백. 주먹에 맞으면 흔들리고, 팀이 정해져 있으면 친 사람을 그 팀으로 바꿈 (None이면 흔들리기만)
UCLASS()
class YOINK_API AYKPunchingStand : public AActor
{
	GENERATED_BODY()

public:
	AYKPunchingStand();

	//서버의 주먹 판정(AYKPlayerCharacter::OnPunchHit)이 부름
	void ReceivePunch(AYKPlayerCharacter* Puncher);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	//흔들려도 판정 박스는 제자리에 있게 메시와 박스를 같은 부모 아래 둠
	UPROPERTY(VisibleAnywhere, Category = "Punching Stand")
	TObjectPtr<USceneComponent> StandRoot;

	//흔들림의 중심. 메시 바닥 가운데에 놓고 이걸 돌림. 기준점이 메시 밖에 있는 메시(나무 더미)도 바닥 기준으로 흔들림
	UPROPERTY(VisibleAnywhere, Category = "Punching Stand")
	TObjectPtr<USceneComponent> WobblePivot;

	//흔들리는 샌드백 메시. 에디터에서 SM_LB_PunchingStand와 팀 색 머티리얼을 넣음. 피벗이 바닥에 있어야 바닥 기준으로 흔들림
	UPROPERTY(VisibleAnywhere, Category = "Punching Stand")
	TObjectPtr<UStaticMeshComponent> StandMesh;

	//주먹 판정은 Pawn 타입만 찾아서(YKMeleeHitBoxComponent.cpp 57) 이 박스만 Pawn 타입. 반응은 전부 꺼서 아무것도 막지 않음
	UPROPERTY(VisibleAnywhere, Category = "Punching Stand")
	TObjectPtr<UBoxComponent> PunchTarget;

	//치면 이 팀으로 바뀜. None이면 팀은 안 바뀌고 흔들리기만 함
	UPROPERTY(EditInstanceOnly, Category = "Punching Stand")
	EYKTeam TeamToJoin = EYKTeam::None;

	//주먹 한 번이 여러 프레임 닿아도 한 번만 반응하게 이 시간 안의 다음 타격은 무시함
	UPROPERTY(EditAnywhere, Category = "Punching Stand", meta = (ClampMin = "0.0", Units = "s"))
	float PunchCooldownSeconds = 0.5f;

	//처음 기우는 최대 각도
	UPROPERTY(EditAnywhere, Category = "Punching Stand|Wobble", meta = (ClampMin = "0.0", Units = "deg"))
	float WobbleAngle = 15.0f;

	//흔들림이 완전히 멈출 때까지 걸리는 시간
	UPROPERTY(EditAnywhere, Category = "Punching Stand|Wobble", meta = (ClampMin = "0.1", Units = "s"))
	float WobbleSeconds = 1.2f;

	//1초에 몇 번 왕복하는지
	UPROPERTY(EditAnywhere, Category = "Punching Stand|Wobble", meta = (ClampMin = "0.1"))
	float WobbleFrequency = 2.5f;

	//맞았을 때 그 자리에서 나는 소리. 기본은 캐릭터 주먹 타격음, 나무 더미 등은 레벨에서 골라 바꿈 (여러 개 선택 후 한 번에)
	UPROPERTY(EditAnywhere, Category = "Punching Stand|Sound")
	TObjectPtr<USoundBase> HitSound;

	//흔들림은 화면에만 보이는 것이라 모두에게 한 번 알리고 각자 재생함. 놓쳐도 다음 타격에 다시 오니 Unreliable
	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayWobble(FVector_NetQuantizeNormal PunchDirection);

	//서버: 마지막으로 반응한 시각
	double LastPunchTime = -1000.0;

	//클라: 흔들림 진행 시간과 기우는 축
	float WobbleElapsed = 0.0f;
	FVector WobbleAxis = FVector::ForwardVector;
};
