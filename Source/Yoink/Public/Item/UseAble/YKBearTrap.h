#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKBearTrap.generated.h"

class ACharacter;
class APlayerState;
class UBoxComponent;
class UStaticMeshComponent;

//플레이어가 자기 팀 아지트 안 발밑에 까는 곰덫임. 상대 팀 플레이어가 밟으면 못 움직이게 하고 사라짐
//놓은 팀 화면에만 보이고, 한 사람당 1개만 깔려 있을 수 있음
UCLASS(Blueprintable)
class YOINK_API AYKBearTrap : public AActor
{
	GENERATED_BODY()

public:
	AYKBearTrap();

	//서버에서 호출함. 놓은 사람이 자기 팀 아지트 안에 있고 그 사람이 깐 덫이 없으면 발밑 바닥에 만듦. 못 놓은 이유는 OutFailReason에 담음
	static AYKBearTrap* TryPlace(TSubclassOf<AYKBearTrap> TrapClass, ACharacter* Placer, FString& OutFailReason);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//밟았는지 확인하는 영역임. 크기는 BP에서 메시에 맞춤
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UBoxComponent> TriggerBox;

	//덫 모양임. 메시는 BP에서 지정함
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UStaticMeshComponent> TrapMesh;

private:
	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	//이 화면 플레이어가 놓은 팀이 아니면 숨김
	UFUNCTION()
	void OnRep_OwnerTeamId();

	//놓은 팀임. 이 팀만 덫을 보고, 이 팀은 밟아도 걸리지 않음
	UPROPERTY(ReplicatedUsing = OnRep_OwnerTeamId)
	int32 OwnerTeamId = INDEX_NONE;

	//깐 사람임. 서버에서만 씀. 이 사람의 덫이 사라져야 다시 깔 수 있음
	TWeakObjectPtr<APlayerState> PlacerState;
};
