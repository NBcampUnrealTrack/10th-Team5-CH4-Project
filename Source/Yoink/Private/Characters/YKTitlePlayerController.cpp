#include "Characters/YKTitlePlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
//타이틀 UI 작업 희중
#include "UI/YKMainMenuWidget.h"
#include "Blueprint/UserWidget.h"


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

//타이틀 UI 작업 희중
void AYKTitlePlayerController::BeginPlay()
{
    Super::BeginPlay();

    // 로컬 플레이어만 UI 생성
    if (!IsLocalController())
    {
        return;
    }

    // 메인 메뉴 생성
    if (MainMenuWidgetClass)
    {
        MainMenuWidget = CreateWidget<UYKMainMenuWidget>(
            this,
            MainMenuWidgetClass
        );

        if (IsValid(MainMenuWidget))
        {
            MainMenuWidget->AddToViewport();
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("MainMenuWidgetClass is not assigned."));
    }

    // 마우스 커서 표시
    bShowMouseCursor = true;

    // UI와 게임 입력 함께 허용
    FInputModeGameAndUI InputMode;
    InputMode.SetHideCursorDuringCapture(false);

    SetInputMode(InputMode);
}