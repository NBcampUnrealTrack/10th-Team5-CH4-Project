#include "Characters/YKTitlePlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Core/YKGameUserSettings.h"
#include "Engine/Engine.h"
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

    //누리 서버: 패키징 게임에서는 엔진/블루프린트 화면 디버그 글자(AddOnScreenDebugMessage, Print String)를 전부 끔
    //에디터(PIE)에서는 팀원 디버깅용으로 그대로 보임. 엔진 설정 값 bEnableOnScreenDebugMessages (Engine.h 1784-1790)
#if !WITH_EDITOR
    if (GEngine)
    {
        GEngine->bEnableOnScreenDebugMessages = false;
        GEngine->bEnableOnScreenDebugMessagesDisplay = false;
    }
#endif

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