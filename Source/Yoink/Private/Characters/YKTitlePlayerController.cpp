#include "Characters/YKTitlePlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Core/YKGameUserSettings.h"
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

    //누리 서버: 게임 켜자마자 저장된 볼륨 반영 (타이틀 BGM부터)
    if (const UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
    {
        YKSettings->ApplyVolumes(this);
    }

    // 캐릭터 이동 및 시점 입력 차단
    SetIgnoreMoveInput(true);
    SetIgnoreLookInput(true);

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

            // 마우스 커서 표시
            bShowMouseCursor = true;

            // UI 전용 입력 모드
            FInputModeUIOnly InputMode;
            SetInputMode(InputMode);

            UE_LOG(
                LogTemp,
                Log,
                TEXT("[Title] Main Menu Initialized - Game Input Disabled")
            );
        }
    }
    else
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("MainMenuWidgetClass is not assigned.")
        );
    }
}