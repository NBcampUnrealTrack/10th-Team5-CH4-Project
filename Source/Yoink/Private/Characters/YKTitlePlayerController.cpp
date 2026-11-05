#include "Characters/YKTitlePlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"

void AYKTitlePlayerController::JoinServer()
{
	UE_LOG(LogTemp, Log, TEXT("[Title] 서버 접속 시도: %s"), *ServerAddress);

	ClientTravel(ServerAddress, TRAVEL_Absolute);
}

void AYKTitlePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	//시연용 임시 키 설정 (enter)
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AYKTitlePlayerController::JoinServer);
}