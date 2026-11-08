#pragma once

#include "CoreMinimal.h"
#include "AI/Base/YKAICharacter.h"
#include "YKAIPoliceCharacter.generated.h"

class UAnimMontage;
class UStaticMeshComponent;
class UYKAIPatrolComponent;

//순찰 컴포넌트를 가진 경찰 캐릭터임
UCLASS()
class YOINK_API AYKAIPoliceCharacter : public AYKAICharacter
{
	GENERATED_BODY()

public:
	AYKAIPoliceCharacter();

	//공격 애니메이션을 모든 클라이언트에서 재생함. 맞는 판정은 서버의 공격 Task가 맡음
	UFUNCTION(NetMulticast, Unreliable)
	void MC_PlayAttackMontage();

private:
	virtual void BeginPlay() override;

	//레벨에 놓은 경찰마다 순찰 지점을 넣을 수 있게 UPROPERTY로 노출함
	UPROPERTY(VisibleAnywhere, Category = "Police|Patrol")
	TObjectPtr<UYKAIPatrolComponent> PatrolComponent;

	//경찰봉을 넣을 칸임. BP에서 메시를 지정함
	UPROPERTY(VisibleAnywhere, Category = "Police|Attack")
	TObjectPtr<UStaticMeshComponent> BatonMesh;

	//경찰봉을 붙일 메시 소켓 이름임. 비어 있으면 메시 기준점에 붙음
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack")
	FName BatonSocketName;

	//공격 애니메이션 칸임. 비어 있으면 재생 없이 판정만 함
	UPROPERTY(EditDefaultsOnly, Category = "Police|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;
};
