#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "YKPlayerController.generated.h"

//입력을 받아 담당 기능으로 요청을 넘기는 기반 클래스임
UCLASS()
class YOINK_API AYKPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
 
	UFUNCTION(Server, Reliable)
	void CTS_StartMatch();

private:
	virtual void SetupInputComponent() override;
};
