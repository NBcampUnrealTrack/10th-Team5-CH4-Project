#include "Characters/YKPlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Core/YKLobbyGameMode.h"

void AYKPlayerController::CTS_StartMatch_Implementation()
{
	if (!HasAuthority()) { return; }

	AYKLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<AYKLobbyGameMode>();
	if (LobbyGameMode == nullptr) { return; }

	LobbyGameMode->TravelToMatch();
}

void AYKPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	//시연용 임시 시작 키. (현재 enter)
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AYKPlayerController::CTS_StartMatch);
}