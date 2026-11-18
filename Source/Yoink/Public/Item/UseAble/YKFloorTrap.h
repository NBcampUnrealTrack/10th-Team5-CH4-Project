#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Characters/YKPlayerCharacter.h"
#include "YKFloorTrap.generated.h"

class ACharacter;
class APlayerState;
class UBoxComponent;
class UStaticMeshComponent;

//플레이어가 자기 팀 아지트 안 발밑에 까는 덫의 공통 부분임. 상대 팀 플레이어가 밟으면 덫 효과를 걸고 사라짐
//놓은 팀 화면에만 보이고, 한 사람당 같은 덫은 1개만 깔려 있을 수 있음. 곰덫·끈끈이 덫이 효과 종류만 바꿔 씀
UCLASS(Abstract)
class YOINK_API AYKFloorTrap : public AActor
{
	GENERATED_BODY()

public:
	AYKFloorTrap();

	//서버에서 호출함. 놓은 사람이 자기 팀 아지트 안에 있고 그 사람이 깐 덫이 없으면 발밑 바닥에 만듦. 못 놓은 이유는 OutFailReason에 담음
	static AYKFloorTrap* TryPlace(TSubclassOf<AYKFloorTrap> TrapClass, ACharacter* Placer, FString& OutFailReason);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//밟았는지 확인하는 영역임. 크기는 BP에서 메시에 맞춤
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UBoxComponent> TriggerBox;

	//덫 모양임. 메시는 BP에서 지정함
	UPROPERTY(VisibleAnywhere, Category = "Trap")
	TObjectPtr<UStaticMeshComponent> TrapMesh;

	//밟은 플레이어에게 거는 효과임. 자식 클래스가 정함
	UPROPERTY(EditDefaultsOnly, Category = "Trap")
	EYKTrapEffect TrapEffect = EYKTrapEffect::None;

	//효과가 이어지는 시간(초)임
	UPROPERTY(EditDefaultsOnly, Category = "Trap")
	float EffectDuration = 3.0f;

	//감속일 때 이동 속도에 곱하는 값임. 묶임에는 안 씀
	UPROPERTY(EditDefaultsOnly, Category = "Trap")
	float SlowMultiplier = 0.5f;

	//밟혀서 닫혔을 때 모든 화면에서 부름. 곰덫은 여기서 턱을 닫음
	virtual void PlaySprungVisual() {}

private:
	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	//이 화면 플레이어가 놓은 팀이 아니면 숨김
	UFUNCTION()
	void OnRep_OwnerTeamId();

	//밟히면 모두에게 보이고 닫히는 모습을 틂
	UFUNCTION()
	void OnRep_Sprung();

	//놓은 팀임. 이 팀만 덫을 보고, 이 팀은 밟아도 걸리지 않음
	UPROPERTY(ReplicatedUsing = OnRep_OwnerTeamId)
	int32 OwnerTeamId = INDEX_NONE;

	//밟혔는지임. 밟힌 덫은 잠깐 남았다 사라지고 설치 개수에 세지 않음
	UPROPERTY(ReplicatedUsing = OnRep_Sprung)
	bool bSprung = false;

	//깐 사람임. 서버에서만 씀. 이 사람의 덫이 사라져야 다시 깔 수 있음
	TWeakObjectPtr<APlayerState> PlacerState;
};
