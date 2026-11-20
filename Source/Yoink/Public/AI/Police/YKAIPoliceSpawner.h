#pragma once

#include "CoreMinimal.h"
#include "Engine/TargetPoint.h"
#include "YKAIPoliceSpawner.generated.h"

class AYKAIPoliceCharacter;

//서버에서 NavMesh 위 랜덤 위치에 경찰을 만드는 액터임. 맵마다 바닥에 하나만 놓음
UCLASS()
class YOINK_API AYKAIPoliceSpawner : public ATargetPoint
{
	GENERATED_BODY()

public:
	//서버의 게임모드가 게임 시작 때 호출함. 여러 번 호출해도 한 번만 시작함
	UFUNCTION(BlueprintCallable, Category = "Police|Spawn")
	void StartSpawning();

	//서버의 게임모드가 경기가 끝날 때 호출함. 더 만들지 않고 이 스포너가 만든 경찰과 컨트롤러를 없앰
	UFUNCTION(BlueprintCallable, Category = "Police|Spawn")
	void StopSpawning();

private:
	virtual void BeginPlay() override;

	//목표 수보다 적으면 만듦. NavMesh가 늦게 준비돼도 다음 확인 때 다시 시도함
	void UpdateSpawn();

	bool SpawnPolice();
	bool IsFarFromPlayers(const FVector& Location) const;

	UPROPERTY(EditAnywhere, Category = "Police|Spawn")
	TSubclassOf<AYKAIPoliceCharacter> PoliceClass;

	//게임모드 호출 없는 시험 맵에서 켬. 실제 맵에서는 끄고 StartSpawning을 호출함
	UPROPERTY(EditAnywhere, Category = "Police|Spawn")
	bool bAutoStart = true;

	//게임 시작 때 만드는 경찰 수임
	UPROPERTY(EditAnywhere, Category = "Police|Spawn", meta = (ClampMin = "0"))
	int32 PoliceCount = 2;

	//마지막 날에 추가하는 경찰 수임
	UPROPERTY(EditAnywhere, Category = "Police|Spawn", meta = (ClampMin = "0"))
	int32 LastDayExtraCount = 1;

	//시작 위치와 플레이어에게서 떨어져야 하는 거리임. 단위는 cm임
	UPROPERTY(EditAnywhere, Category = "Police|Spawn", meta = (ClampMin = "0.0"))
	float MinPlayerDistance = 1500.0f;

	int32 SpawnedCount = 0;

	FTimerHandle SpawnTimer;
};
