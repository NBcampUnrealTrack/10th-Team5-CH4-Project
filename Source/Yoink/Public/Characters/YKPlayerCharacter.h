#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YKPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;

//플레이어 몸체 기반 클래스임. 이동·카메라·외형은 여기에 이어서 구현함
UCLASS()
class YOINK_API AYKPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	//캐릭터의 기본 카메라 컴포넌트를 생성하고 부착 관계를 설정함
	AYKPlayerCharacter();

private:
	//플레이어가 바라볼 화면의 위치·방향과 시야각을 담당함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	//캐릭터를 기준으로 카메라의 거리와 배치 방향을 조절함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> SpringArm;
};
