#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YKAICharacter.generated.h"

//AI 캐릭터들이 공통으로 상속하는 베이스임
UCLASS(Abstract)
class YOINK_API AYKAICharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AYKAICharacter();

	//서버에서 주변 살피기 Task가 시작·끝날 때 바꿈. 클라이언트도 이 값을 보고 둘러보기 모션을 고름
	void SetLookingAround(bool bNewLookingAround);
	bool IsLookingAround() const { return bLookingAround; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	//복제된 둘러보기 상태를 소리 등에도 쓸 수 있게 함
	UFUNCTION()
	virtual void OnRep_LookingAround();

private:
	//AI 판단은 서버에만 있어서 클라이언트에 복제함
	UPROPERTY(ReplicatedUsing = OnRep_LookingAround)
	bool bLookingAround = false;
};
