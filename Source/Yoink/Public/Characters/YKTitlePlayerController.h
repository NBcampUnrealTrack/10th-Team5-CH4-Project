#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "YKTitlePlayerController.generated.h"

//타이틀 화면 입력 담당. 키를 누르면 데디 서버에 접속하게
UCLASS()
class YOINK_API AYKTitlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	//ServerAddress로 접속함. 타이틀 UI의 시작 버튼도 이 함수를 부를 예정
	UFUNCTION(BlueprintCallable, Category = "Title")
	void JoinServer();

private:
	virtual void SetupInputComponent() override;

	//접속할 데디 서버 주소. 같은 PC 시연 기준이고, 다른 PC는 콘솔에서 open IP:7777로 접속
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Title", meta = (AllowPrivateAccess = "true"))
	FString ServerAddress = TEXT("127.0.0.1:7777");
};
