#include "Characters/YKPlayerController.h"
#include "Components/InputComponent.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKTrapSkillComponent.h"
#include "UI/YKTrapWheelWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/InputSettings.h"
#include "Item/YKBaseItem.h"
#include "InputCoreTypes.h"
#include "Core/YKLobbyGameMode.h"
#include "Core/YKLobbyGameState.h"
#include "Core/YKPlayerState.h"
#include "Core/YKGameUserSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/YKPlayerCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/IConsoleManager.h"
//HUD희중
#include "Blueprint/UserWidget.h"
#include "Core/Steal/YKStealGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "OnlineSubsystem.h"
#include "Interfaces/VoiceInterface.h"
#include "UI/YKVoiceIndicatorWidget.h"
#include "Engine/Texture2D.h"
#include "UI/Steal/YKStealHUDWidget.h"
#include "UI/Steal/YKDayPhaseWidget.h"
#include "UI/Steal/YKMatchIntroWidget.h"
#include "UI/YKLobbyWidget.h"
#include "UI/Steal/YKResultWidget.h"
#include "Core/Steal/YKStealGameMode.h"
#include "UI/InGame/YKPauseMenuWidget.h"
#include "Core/YKSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "UI/InGame/YKConnectionFailureWidget.h"
#include "UI/InGame/YKStealItemHUDWidget.h"

namespace
{
	//[테스트] 1이면 상호작용 키를 길게 누르다 떼도 줍기를 취소하지 않음. 같이 훔치기를 혼자 확인할 때 씀
	TAutoConsoleVariable<int32> CVarYKKeepInteract(TEXT("yk.Debug.KeepInteract"), 0, TEXT("Keep pickup progress after releasing the interact key (test co-op stealing alone)."));
	//아래로 40도 내려다보며 시작하고, 아래로 10도·위로 20도 더 회전할 수 있음
	constexpr float DefaultCameraPitch = -40.0f;
	constexpr float CameraPitchDownRange = 10.0f;
	constexpr float CameraPitchUpRange = 20.0f;
	constexpr float MinCameraPitch = DefaultCameraPitch - CameraPitchDownRange;
	constexpr float MaxCameraPitch = DefaultCameraPitch + CameraPitchUpRange;
	constexpr int32 PlayerMappingPriority = 0;
}


AYKPlayerController::AYKPlayerController()
{
	static ConstructorHelpers::FObjectFinder<UInputAction> WheelAction(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_TrapWheel"));
	TrapWheelAction = WheelAction.Object;
	static ConstructorHelpers::FClassFinder<UYKTrapWheelWidget> Widget(TEXT("/Game/AYoink/Characters/UI/WBP_TrapWheel"));
	TrapWheelClass = Widget.Class;
	//기본 입력 에셋을 생성자에서 찾아 연결함. 에셋 이동·이름 변경 시 경로도 갱신해야 함
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MappingContextAsset(
		TEXT("/Game/AYoink/Characters/Inputs/IMC_Player.IMC_Player"));
	if (MappingContextAsset.Succeeded())
	{
		PlayerMappingContext = MappingContextAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> MoveActionAsset(
		TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Move.IA_Move"));
	if (MoveActionAsset.Succeeded())
	{
		MoveAction = MoveActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> LookActionAsset(
		TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Look.IA_Look"));
	if (LookActionAsset.Succeeded())
	{
		LookAction = LookActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> SprintActionAsset(
		TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Sprint.IA_Sprint"));
	if (SprintActionAsset.Succeeded())
	{
		SprintAction = SprintActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> JumpActionAsset(
		TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Jump.IA_Jump"));
	if (JumpActionAsset.Succeeded())
	{
		JumpAction = JumpActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> AttackActionAsset(
		TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Attack.IA_Attack"));
	if (AttackActionAsset.Succeeded())
	{
		AttackAction = AttackActionAsset.Object;
	}
	InteractAction = FSoftObjectPath(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Interact.IA_Interact"));
	DashAction = FSoftObjectPath(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Dash.IA_Dash"));
	//T 래그돌은 정식 조작이라 모든 빌드에서 연결함
	DebugRagdollAction = FSoftObjectPath(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_DebugRagdoll.IA_DebugRagdoll"));
}

void AYKPlayerController::BeginPlay()
{
	Super::BeginPlay();

	//개인 시점 설정은 로컬 컨트롤러의 카메라 매니저에만 적용함
	if (!IsLocalController())
	{
		return;
	}

	//누리 서버: 저장된 볼륨 반영 (로비/경기 맵에서 바로 시작하는 PIE도 적용되게)
	if (const UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings())
	{
		YKSettings->ApplyVolumes(this);
	}

	//누리 서버: 경기 음악. 0.2초마다 페이즈와 남은 시간을 보고 곡을 고름 (로비에는 경기 GameState가 없어 아무것도 안 함)
	GetWorldTimerManager().SetTimer(MatchMusicTimer, this, &AYKPlayerController::UpdateMatchMusic, 0.2f, true);

	//누리 서버: 보이스 표시. 엔진이 실제 음성이 오가기 시작/끝날 때 알려 줌 (내 것은 Trigger Local, 남은 Trigger Remote)
	IOnlineSubsystem* VoiceOnlineSubsystem = IOnlineSubsystem::Get();
	IOnlineVoicePtr TalkingVoiceInterface = VoiceOnlineSubsystem ? VoiceOnlineSubsystem->GetVoiceInterface() : nullptr;
	if (TalkingVoiceInterface.IsValid())
	{
		TalkingStateChangedHandle = TalkingVoiceInterface->AddOnPlayerTalkingStateChangedDelegate_Handle(
			FOnPlayerTalkingStateChangedDelegate::CreateUObject(this, &AYKPlayerController::OnPlayerTalkingStateChanged));
	}

	//엔진의 시점 갱신 과정에서 Pitch를 지정 범위로 제한함
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = MinCameraPitch;
		PlayerCameraManager->ViewPitchMax = MaxCameraPitch;
	}

	//다른 매핑은 유지하고 이 로컬 플레이어에게 조작 매핑을 추가함
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (PlayerMappingContext)
			{
				InputSubsystem->AddMappingContext(PlayerMappingContext, PlayerMappingPriority);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("YKPlayerController: PlayerMappingContext is missing. Check the default asset path and BP overrides."));
			}
		}
	}

	//HUD희중 + 페이즈입력잠금 희중
	// 경기용 GameState가 존재하는 경우에만 HUD 생성
	InitializeStealUI();


	//lobby일때는 마우스포인터가 보이게
	// 로비 맵인지 확인
	const FString CurrentMapName = GetWorld()->GetMapName();

	if (CurrentMapName.Contains(TEXT("L_Lobby")))
	{
		// 마우스 포인터 표시
		bShowMouseCursor = true;

		// 게임 입력과 UI 입력 동시 허용
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);

		SetInputMode(InputMode);
		FocusOwnGameViewport();

		// 로비에서는 캐릭터 가능
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);

		// 로컬 클라이언트에서만 로비 UI 생성
		if (IsLocalController() && LobbyWidgetClass)
		{
			LobbyWidget = CreateWidget<UYKLobbyWidget>(
				this,
				LobbyWidgetClass
			);

			if (IsValid(LobbyWidget))
			{
				LobbyWidget->AddToViewport();

				UE_LOG(
					LogTemp,
					Log,
					TEXT("[LobbyUI] Lobby widget created successfully.")
				);
			}
		}
	}
}


void AYKPlayerController::UpdateRotation(float InDeltaTime)
{
	//복제된 폰이 먼저 화면에 잡힐 수 있어 첫 회전 갱신에서 기본 각도를 적용함
	APawn* ControlledPawn = GetPawn();
	if (TrapWheel && (!WheelPawn.IsValid() || WheelPawn.Get() != ControlledPawn)) CloseTrapWheel();
	if (!ControlledPawn)
	{
		CameraInitializedPawn.Reset();
	}
	else if (IsLocalController() && IsValid(ControlledPawn) && CameraInitializedPawn.Get() != ControlledPawn)
	{
		FRotator ViewRotation = GetControlRotation();
		ViewRotation.Pitch = DefaultCameraPitch;
		SetControlRotation(ViewRotation);
		CameraInitializedPawn = ControlledPawn;
	}

	//초기화 후에도 엔진의 입력 처리와 Pitch 제한은 그대로 사용함
	Super::UpdateRotation(InDeltaTime);
}


void AYKPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveMatchIntro();
	StopSprint();
	StopJump();
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (PlayerMappingContext)
			{
				InputSubsystem->RemoveMappingContext(PlayerMappingContext);
			}
		}
	}

	//페이즈입력잠금 희중
	// GameState 이벤트 구독 해제
	if (AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>())
	{
		StealGameState->OnGameplayInputLockChanged.RemoveDynamic(
			this,
			&AYKPlayerController::HandleGameplayInputLockChanged
		);

		StealGameState->OnPhaseChanged.RemoveDynamic(
			this,
			&AYKPlayerController::HandleStealPhaseChanged
		);
	}

	CloseTrapWheel();

	// 연결 실패 이벤트 구독 해제
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UYKSessionSubsystem* SessionSubsystem =
			GameInstance->GetSubsystem<UYKSessionSubsystem>())
		{
			SessionSubsystem->OnJoinRoomFailed.RemoveDynamic(
				this,
				&AYKPlayerController::HandleConnectionFailure
			);
		}
	}

	//누리 서버: 엔진 보이스 신호 등록 해제 (컨트롤러가 사라진 뒤 불리지 않게)
	if (TalkingStateChangedHandle.IsValid())
	{
		IOnlineSubsystem* VoiceOnlineSubsystem = IOnlineSubsystem::Get();
		if (IOnlineVoicePtr TalkingVoiceInterface = VoiceOnlineSubsystem ? VoiceOnlineSubsystem->GetVoiceInterface() : nullptr)
		{
			TalkingVoiceInterface->ClearOnPlayerTalkingStateChangedDelegate_Handle(TalkingStateChangedHandle);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AYKPlayerController::CTS_DebugRagdoll_Implementation()
{
	//T 래그돌(스스로 넘어지기)은 정식 조작이라 모든 빌드에서 동작함
	//페이즈입력잠금 희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	if (AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>())
	{
		if (UYKStatusEffectComponent* Status = PlayerCharacter->FindComponentByClass<UYKStatusEffectComponent>())
		{
			if (Status->GetCurrentStatus() == EYKStatusEffect::None && PlayerCharacter->GetMesh()->GetPhysicsAsset())
			{
				constexpr float DebugHitDamage = 10.0f;
				Status->ApplyRagdoll(PlayerCharacter->GetActorForwardVector(), DebugHitDamage);
			}
		}
	}
}

// 연결 실패 UI 표시
void AYKPlayerController::HandleConnectionFailure(const FString& Reason)
{
	if (!IsLocalController())
	{
		return;
	}

	// 이미 표시 중이면 중복 생성하지 않음
	if (IsValid(ConnectionFailureWidget))
	{
		return;
	}

	if (!ConnectionFailureWidgetClass)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[ConnectionFailure] WidgetClass is missing.")
		);
		return;
	}

	// 연결 실패 UI 생성
	ConnectionFailureWidget = CreateWidget<UYKConnectionFailureWidget>(
		this,
		ConnectionFailureWidgetClass
	);

	if (!IsValid(ConnectionFailureWidget))
	{
		return;
	}

	// 오류 메시지 설정
	ConnectionFailureWidget->SetErrorMessage(Reason);

	// 메인 메뉴 버튼 이벤트 연결
	ConnectionFailureWidget->OnMainMenuRequested.AddUniqueDynamic(
		this,
		&AYKPlayerController::HandleConnectionFailureMainMenu
	);

	// UI 표시
	ConnectionFailureWidget->AddToViewport(200);

	// 게임 조작 제한
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	// 마우스 커서 표시
	bShowMouseCursor = true;

	// UI 전용 입력 모드
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(
		ConnectionFailureWidget->TakeWidget()
	);
	InputMode.SetLockMouseToViewportBehavior(
		EMouseLockMode::DoNotLock
	);

	SetInputMode(InputMode);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[ConnectionFailure] UI displayed: %s"),
		*Reason
	);
}

// 연결 실패 UI에서 메인 메뉴 버튼 클릭
void AYKPlayerController::HandleConnectionFailureMainMenu()
{
	if (!IsLocalController())
	{
		return;
	}

	// 중복 입력 방지
	if (IsValid(ConnectionFailureWidget))
	{
		ConnectionFailureWidget->SetIsEnabled(false);
	}

	// 기존 세션 서브시스템의 방 나가기 기능 사용
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UYKSessionSubsystem* SessionSubsystem =
			GameInstance->GetSubsystem<UYKSessionSubsystem>())
		{
			SessionSubsystem->LeaveRoom();
		}
	}
}

void AYKPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	//미믹 설치 임시 키 (현재 G). IMC_Player에서 안 쓰는 키로 골랐고, 입력 에셋이 정해지면 IA로 옮김



	//누리 서버: 로비 준비 임시 키 (현재 R). IMC_Player에서 안 쓰는 키이고, 대기실 UI 버튼이 생기면 같은 함수를 부름
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AYKPlayerController::ToggleReady);

	//누리 서버: Enter = 로비 채팅 입력 시작. 입력칸에 포커스가 가면 키는 입력칸이 먼저 받아서 WASD로 캐릭터가 안 움직임
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AYKPlayerController::FocusLobbyChat);

	//누리 서버: 보이스 키. V = 전체(거리 감쇠), B = 팀 대화. 누르는 동안만 말함. IMC_Player에서 안 쓰는 키
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AYKPlayerController::StartAllVoice);
	InputComponent->BindKey(EKeys::V, IE_Released, this, &AYKPlayerController::StopVoice);
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AYKPlayerController::StartTeamVoice);
	InputComponent->BindKey(EKeys::B, IE_Released, this, &AYKPlayerController::StopVoice);
	//ESC는 원판이 열려 있을 때만 닫음. 입력을 소비하지 않아 다른 ESC 동작은 그대로 받음
	// ESC 입력 희중수정
	InputComponent->BindKey(
		EKeys::Escape,
		IE_Pressed,
		this,
		&AYKPlayerController::HandleEscapePressed
	).bConsumeInput = true;

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Warning, TEXT("YKPlayerController: EnhancedInputComponent is required."));
		return;
	}

	//입력이 활성화된 동안 각 액션의 값을 처리 함수에 전달함
	if (UInputAction* Action = DebugRagdollAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, &AYKPlayerController::CTS_DebugRagdoll);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[DebugRagdoll] Missing IA_DebugRagdoll."));
	}
	if (UInputAction* Action = DashAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, &AYKPlayerController::Dash);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Dash] Missing IA_Dash."));
	}
	if (UInputAction* Action = InteractAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, &AYKPlayerController::Interact);
		//누르고 있어야 줍는 아이템은 키를 떼면 취소함
		EnhancedInput->BindAction(Action, ETriggerEvent::Completed, this, &AYKPlayerController::InteractReleased);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[ItemInteract] Missing IA_Interact."));
	}
	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AYKPlayerController::Move);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &AYKPlayerController::StopMove);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AYKPlayerController::StopMove);
	}
	if (TrapWheelAction)
	{
		EnhancedInput->BindAction(TrapWheelAction, ETriggerEvent::Started, this, &ThisClass::OpenTrapWheel);
		EnhancedInput->BindAction(TrapWheelAction, ETriggerEvent::Completed, this, &ThisClass::ConfirmTrapWheel);
		EnhancedInput->BindAction(TrapWheelAction, ETriggerEvent::Canceled, this, &ThisClass::CloseTrapWheel);
	}
	if (LookAction)
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AYKPlayerController::Look);
	}
	if (SprintAction)
	{
		//키를 떼거나 입력이 취소된 경우 모두 달리기 요청을 해제함
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &AYKPlayerController::StartSprint);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &AYKPlayerController::StopSprint);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AYKPlayerController::StopSprint);
	}
	//점프는 캐릭터의 기본 이동 기능에 맡기고 키 해제·취소도 전달함
	if (JumpAction)
	{
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &AYKPlayerController::StartJump);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &AYKPlayerController::StopJump);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AYKPlayerController::StopJump);
	}
	if (AttackAction)
	{
		//누르고 있는 동안 반복하지 않고 한 번 누를 때 한 번 요청함
		EnhancedInput->BindAction(AttackAction, ETriggerEvent::Started, this, &AYKPlayerController::Attack);
	}
	if (!MoveAction || !LookAction || !SprintAction || !JumpAction || !AttackAction)
	{
		UE_LOG(LogTemp, Warning, TEXT("YKPlayerController: An input action is missing (Move, Look, Sprint, Jump or Attack). Check the default asset paths and BP overrides."));
	}
}

void AYKPlayerController::Move(const FInputActionValue& Value)
{
	//페이즈입력잠금 이희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	//Pitch를 제외해 위아래를 바라봐도 지면 기준 방향으로 이동함
	const FVector2D MovementInput = Value.Get<FVector2D>();
	const FRotator YawRotation(0.0f, GetControlRotation().Yaw, 0.0f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	const AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(ControlledPawn);
	auto* Movement = PlayerCharacter ? Cast<UYKCharacterMovementComponent>(PlayerCharacter->GetCharacterMovement()) : nullptr;
	//벽에 붙어 있으면 화면에서 벽에 가장 가까운 방향키가 붙기, 반대 키가 놓기, 나머지 두 키가 벽 따라 이동이 됨
	//카메라를 돌려도 키 배치가 바뀌지 않게 처음 붙을 때 정한 축을 떨어질 때까지 유지함
	FVector MoveForward = ForwardDirection;
	FVector MoveRight = RightDirection;
	FVector WallIn;
	FVector WallRight;
	if (Movement && Movement->GetWallAxes(WallIn, WallRight))
	{
		const float InX = FVector::DotProduct(WallIn, RightDirection);
		const float InY = FVector::DotProduct(WallIn, ForwardDirection);
		if (WallKeyAxis < 0)
		{
			WallKeyAxis = FMath::Abs(InY) >= FMath::Abs(InX) ? 1 : 0;
		}
		const auto SignOf = [](float Value) { return Value >= 0.0f ? 1.0f : -1.0f; };
		if (WallKeyAxis == 1)
		{
			MoveForward = WallIn * SignOf(InY);
			MoveRight = WallRight * SignOf(FVector::DotProduct(WallRight, RightDirection));
		}
		else
		{
			MoveRight = WallIn * SignOf(InX);
			MoveForward = WallRight * SignOf(FVector::DotProduct(WallRight, ForwardDirection));
		}
	}
	else
	{
		WallKeyAxis = -1;
	}
	if (Movement)
	{
		Movement->UpdateLedgeInput(MovementInput, MoveForward, MoveRight);
	}
	ControlledPawn->AddMovementInput(MoveForward, MovementInput.Y);
	ControlledPawn->AddMovementInput(MoveRight, MovementInput.X);
}

void AYKPlayerController::StopMove()
{
	//모든 방향키를 놓으면 Triggered가 호출되지 않으므로 매달리기 입력도 여기서 해제한다.
	if (const auto* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		if (auto* Movement = Cast<UYKCharacterMovementComponent>(PlayerCharacter->GetCharacterMovement()))
		{
			Movement->UpdateLedgeInput(FVector2D::ZeroVector, FVector::ZeroVector, FVector::ZeroVector);
		}
	}
}

void AYKPlayerController::Look(const FInputActionValue& Value)
{
	if (!GetPawn())
	{
		return;
	}

	//함정 원판은 낮(입력 잠금)에도 방향을 고를 수 있어야 해서 잠금 검사보다 먼저 처리함
	if (TrapWheel)
	{
		//IA_Look 감도 대신 실제 마우스 이동량을 화면 픽셀 기준으로 써서 평소 커서처럼 움직이게 함. 마우스 Y는 위가 +라 화면 좌표로 뒤집음
		float MouseX = 0.f, MouseY = 0.f;
		GetInputMouseDelta(MouseX, MouseY);
		//DefaultInput.ini의 마우스 축 Sensitivity(0.07)가 이미 곱해져 있어 되돌려야 실제 픽셀 이동량이 됨
		float MouseSensitivity = 1.f;
		for (const FInputAxisConfigEntry& Entry : GetDefault<UInputSettings>()->AxisConfig)
		{
			if (Entry.AxisKeyName == EKeys::MouseX.GetFName() && Entry.AxisProperties.Sensitivity > KINDA_SMALL_NUMBER)
			{
				MouseSensitivity = Entry.AxisProperties.Sensitivity;
			}
		}
		const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		TrapWheel->AddDirection(FVector2D(MouseX, -MouseY) / (MouseSensitivity * ViewportScale));
		return;
	}

	//페이즈입력잠금희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	//마우스 이동량을 사용하므로 DeltaTime을 추가로 곱하지 않음. 설정의 감도 배수를 곱함 (가운데 = 1배)
	const UYKGameUserSettings* YKSettings = UYKGameUserSettings::GetYKGameUserSettings();
	const FVector2D LookInput = Value.Get<FVector2D>() * (YKSettings ? YKSettings->GetMouseSensitivityScale() : 1.0f);
	AddYawInput(LookInput.X);
	AddPitchInput(LookInput.Y);
}

void AYKPlayerController::StartSprint()
{
	//페이즈입력잠금 희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->SetSprintRequested(true);
	}
}

void AYKPlayerController::StopSprint()
{
	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->SetSprintRequested(false);
	}
}

void AYKPlayerController::Dash()
{
	//원판이 열려 있으면 우클릭은 대시 대신 원판 취소로만 씀
	if (TrapWheel)
	{
		CloseTrapWheel();
		return;
	}
	if (IsGameplayInputLocked())
	{
		return;
	}
	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->RequestDash();
	}
}

void AYKPlayerController::StartJump()
{
	//페이즈입력잠금 희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		if (PlayerCharacter->IsTrapRooted())
		{
			ShowTrapNotice(NSLOCTEXT("Notice", "TrapRooted", "덫에 걸려 움직일 수 없습니다"));
		}
		//지상 점프는 그대로 처리하고, 공중에서 새로 누른 입력은 이동 예측에도 기록함
		if (UYKCharacterMovementComponent* Movement = Cast<UYKCharacterMovementComponent>(PlayerCharacter->GetCharacterMovement()))
		{
			Movement->RequestWallJump();
		}
		PlayerCharacter->Jump();
	}
}

void AYKPlayerController::StopJump()
{
	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->StopJumping();
	}
}

void AYKPlayerController::Interact()
{
	//페이즈입력잠금 희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	//짧게와 길게는 키를 누른 쪽에서 판정해 네트워크 지연이 판정에 섞이지 않게 함
	InteractPressTime = GetWorld()->GetTimeSeconds();
	//짧게 누름 기준 시간은 조종 중인 캐릭터의 DT 값을 씀
	const AYKPlayerCharacter* TapCharacter = Cast<AYKPlayerCharacter>(GetPawn());
	const float TapSeconds = TapCharacter ? TapCharacter->GetCharacterStats().InteractTapSeconds : InteractTapSeconds;
	GetWorldTimerManager().SetTimer(InteractHoldTimer, this, &AYKPlayerController::InteractHoldStarted, TapSeconds, false);
}

float AYKPlayerController::GetInteractHeldSeconds() const
{
	return InteractPressTime < 0.0 ? -1.0f : static_cast<float>(GetWorld()->GetTimeSeconds() - InteractPressTime);
}

void AYKPlayerController::InteractHoldStarted()
{
	if (IsGameplayInputLocked())
	{
		return;
	}

	AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>();
	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->CTS_Interact();

	//지금 범위에 있는 아이템은 방금 요청했으니 다시 보내지 않음
	const UYKCarryComponent* Carry = PlayerCharacter->FindComponentByClass<UYKCarryComponent>();
	LastInteractCandidate = Carry ? Carry->FindPickupCandidate() : nullptr;
	bInteractProgressBegan = false;
	GetWorldTimerManager().SetTimer(InteractRetryTimer, this, &AYKPlayerController::UpdateInteractRetry, 0.1f, true);
}

void AYKPlayerController::UpdateInteractRetry()
{
	AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>();
	const UYKCarryComponent* Carry = PlayerCharacter ? PlayerCharacter->FindComponentByClass<UYKCarryComponent>() : nullptr;
	if (!Carry)
	{
		GetWorldTimerManager().ClearTimer(InteractRetryTimer);
		return;
	}

	//줍기나 먹기가 시작됐으면 이번 누르기는 끝까지 그것만 진행함
	//진행이 0.1초 사이에 끝나 진행 중을 못 보고 지나가도, 요청한 아이템을 이미 들었으면 이번 누르기를 끝냄
	//E 한 번에 한 개만 줍게 해 주변 아이템이 연달아 주워지지 않게 함
	const AActor* Requested = LastInteractCandidate.Get();
	const bool bRequestedCarried = Requested && Carry->GetCarriedItems().ContainsByPredicate(
		[Requested](const TObjectPtr<AYKBaseItem>& Item) { return Item.Get() == Requested; });
	if (Carry->GetPickupProgress() >= 0.0f || bRequestedCarried)
	{
		bInteractProgressBegan = true;
	}
	if (bInteractProgressBegan)
	{
		return;
	}

	//새로 범위에 들어온 아이템만 한 번씩 요청해 거절된 아이템을 반복해서 보내지 않음
	AYKBaseItem* Candidate = Carry->FindPickupCandidate();
	if (Candidate && Candidate != LastInteractCandidate.Get() && Carry->CanCarry(Candidate))
	{
		LastInteractCandidate = Candidate;
		PlayerCharacter->CTS_InteractRetry();
	}
}

void AYKPlayerController::InteractReleased()
{
	InteractPressTime = -1.0;
	GetWorldTimerManager().ClearTimer(InteractRetryTimer);
	LastInteractCandidate.Reset();
	AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>();
	if (GetWorldTimerManager().IsTimerActive(InteractHoldTimer))
	{
		//기준 시간 전에 뗐으면 짧게 누른 것으로 보고 내려놓음
		GetWorldTimerManager().ClearTimer(InteractHoldTimer);
		if (PlayerCharacter)
		{
			PlayerCharacter->CTS_InteractTap();
		}
		return;
	}

	//[테스트] 같이 훔치기를 혼자 확인하려고, 켜 두면 길게 누르다 떼도 줍기가 이어짐. 창을 바꿔 다른 캐릭터로 같은 물건을 누를 수 있음
	if (CVarYKKeepInteract.GetValueOnGameThread() != 0)
	{
		return;
	}

	if (PlayerCharacter)
	{
		PlayerCharacter->CTS_InteractReleased();
	}
}

void AYKPlayerController::OpenTrapWheel()
{
	//함정 설치는 낮(입력 잠금)에도 허용하고 경기가 끝났을 때만 막음
	const AYKStealGameState* StealGameState = GetWorld()->GetGameState<AYKStealGameState>();
	const bool bMatchFinished = StealGameState && StealGameState->GetCurrentPhase() == EYKPhase::Finished;
	if (!IsLocalController() || TrapWheel || bMatchFinished || !GetPawn()) return;
	auto* Skills = GetPawn()->FindComponentByClass<UYKTrapSkillComponent>();
	if (!Skills) return;
	if (!Skills->IsInOwnHideout())
	{
		ShowTrapNotice(NSLOCTEXT("TrapWheel", "OutsideHideout", "아지트 안에서 사용하세요"));
		return;
	}
	if (!TrapWheelClass || Skills->GetStates().IsEmpty()) return;
	TrapWheel = CreateWidget<UYKTrapWheelWidget>(this, TrapWheelClass);
	if (!TrapWheel) return;
	WheelPawn = GetPawn();
	TrapWheel->AddToPlayerScreen(20);
	TrapWheel->SetVisibility(ESlateVisibility::HitTestInvisible);
	TrapWheel->Open(Skills);
}

void AYKPlayerController::ConfirmTrapWheel()
{
	const AYKStealGameState* StealGameState = GetWorld()->GetGameState<AYKStealGameState>();
	const bool bMatchFinished = StealGameState && StealGameState->GetCurrentPhase() == EYKPhase::Finished;
	if (TrapWheel && WheelPawn.IsValid() && WheelPawn.Get() == GetPawn() && !bMatchFinished)
	{
		auto* Skills = GetPawn()->FindComponentByClass<UYKTrapSkillComponent>();
		const int32 Index = TrapWheel->GetSelection();
		const auto* Row = Skills ? Skills->GetRow(Index) : nullptr;
		if (Row && Row->PlaceClass.IsNull())
		{
			//설치할 액터가 아직 없는 칸은 서버에 요청하지 않고 안내만 함
			ShowTrapNotice(NSLOCTEXT("TrapWheel", "NotReady", "아직 준비 중인 함정입니다"));
		}
		else if (Skills && Skills->GetStates().IsValidIndex(Index) && Skills->GetStates()[Index].Charges > 0)
		{
			Skills->ServerUseTrapSkill(Index);
		}
		else if (Skills && Skills->GetStates().IsValidIndex(Index))
		{
			ShowTrapNotice(NSLOCTEXT("TrapWheel", "Recharging", "충전 중입니다"));
		}
	}
	CloseTrapWheel();
}

void AYKPlayerController::ShowTrapNotice(const FText& Text)
{
	//같은 안내를 1초 안에 다시 띄우지 않음. 연타해도 깜빡이지 않고 처음 안내가 그대로 보임
	const double Now = GetWorld()->GetTimeSeconds();
	if (TrapNotice && Text.EqualTo(LastNoticeText) && Now - LastNoticeTime < 1.0)
	{
		return;
	}
	LastNoticeText = Text;
	LastNoticeTime = Now;
	//화면에 짧게 안내함. 이전 안내가 떠 있으면 바꿔 씀
	if (TrapNotice) TrapNotice->RemoveFromParent();
	TrapNotice = TrapWheelClass ? CreateWidget<UYKTrapWheelWidget>(this, TrapWheelClass) : nullptr;
	if (TrapNotice)
	{
		TrapNotice->AddToPlayerScreen(20);
		TrapNotice->SetVisibility(ESlateVisibility::HitTestInvisible);
		TrapNotice->ShowNotice(Text, 1.5f);
	}
}

void AYKPlayerController::CloseTrapWheel()
{
	if (TrapWheel) TrapWheel->RemoveFromParent();
	TrapWheel = nullptr;
	WheelPawn.Reset();
}

void AYKPlayerController::Attack()
{
	//페이즈입력잠금 희중
	if (IsGameplayInputLocked())
	{
		return;
	}

	if (AYKPlayerCharacter* PlayerCharacter = Cast<AYKPlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->RequestAttack();
	}
}

//HUD 희중

// 경기 UI 초기화
void AYKPlayerController::InitializeStealUI()
{
	// 로컬 컨트롤러만 UI를 생성함
	if (!IsLocalController())
	{
		return;
	}

	// 경기용 GameState가 아직 준비되지 않았다면 종료
	// GameState의 BeginPlay 또는 PostSeamlessTravel에서 다시 시도함
	AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>();

	if (!IsValid(StealGameState))
	{
		return;
	}

	// HUD 생성
	CreateStealHUD();

	// GameState 이벤트 연결
	BindStealGameState();

	// 연결 실패 이벤트 연결
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UYKSessionSubsystem* SessionSubsystem =
			GameInstance->GetSubsystem<UYKSessionSubsystem>())
		{
			SessionSubsystem->OnJoinRoomFailed.AddUniqueDynamic(
				this,
				&AYKPlayerController::HandleConnectionFailure
			);
		}
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[StealUI] InitializeStealUI completed. Controller: %s"),
		*GetName()
	);
}

// Seamless Travel 이후 경기 UI 초기화
void AYKPlayerController::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();

	if (!IsLocalController())
	{
		return;
	}

	InitializeStealUI();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[StealUI] PostSeamlessTravel called. Controller: %s"),
		*GetName()
	);
}

// 경기용 GameState가 존재하는 경우에만 HUD 생성
void AYKPlayerController::CreateStealHUD()
{
	// 로컬 컨트롤러만 HUD 생성
	if (!IsLocalController())
	{
		return;
	}

	// =====================================
	// 아이템 HUD 생성
	// =====================================

	if (!IsValid(StealItemHUD))
	{
		if (StealItemHUDClass)
		{
			StealItemHUD = CreateWidget<UUserWidget>(
				this,
				StealItemHUDClass
			);

			if (IsValid(StealItemHUD))
			{
				StealItemHUD->AddToViewport();
			}
		}
		else
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("StealItemHUDClass is not assigned.")
			);
		}
	}

	// =====================================
	// 점수 및 시간 HUD 생성
	// =====================================

	if (!IsValid(StealHUD))
	{
		if (StealHUDClass)
		{
			StealHUD = CreateWidget<UYKStealHUDWidget>(
				this,
				StealHUDClass
			);

			if (IsValid(StealHUD))
			{
				StealHUD->AddToViewport();
			}
		}
		else
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("StealHUDClass is not assigned.")
			);
		}
	}

// =====================================
// 낮 페이즈 UI 생성
// =====================================

	if (!IsValid(DayPhaseWidget))
	{
		if (DayPhaseWidgetClass)
		{
			DayPhaseWidget = CreateWidget<UYKDayPhaseWidget>(
				this,
				DayPhaseWidgetClass
			);

			if (IsValid(DayPhaseWidget))
			{
				DayPhaseWidget->AddToViewport();

				// 최초에는 숨김
				DayPhaseWidget->SetVisibility(
					ESlateVisibility::Collapsed
				);
			}
		}
		else
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("DayPhaseWidgetClass is not assigned.")
			);
		}
	}
}

void AYKPlayerController::HandleEscapePressed()
{
	if (!IsLocalController() || IsValid(MatchIntroWidget))
	{
		return;
	}

	// 트랩 휠이 열려 있다면 먼저 닫음
	if (TrapWheel)
	{
		CloseTrapWheel();
		return;
	}

	// 메뉴가 열려 있다면 닫음
	if (bPauseMenuOpen)
	{
		ClosePauseMenu();
		return;
	}

	// 경기 종료 후에는 결과 화면을 유지
	if (AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>())
	{
		if (StealGameState->GetCurrentPhase() == EYKPhase::Finished)
		{
			return;
		}
	}

	//누리 서버: 경기 맵뿐 아니라 로비에서도 메뉴(설정/나가기)를 열 수 있게 함
	OpenPauseMenu();
}

//메뉴열기
void AYKPlayerController::OpenPauseMenu()
{
	if (!IsLocalController() || bPauseMenuOpen)
	{
		return;
	}

	if (!PauseMenuWidgetClass)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("PauseMenuWidgetClass is missing."));
		return;
	}

	// 메뉴 생성
	if (!IsValid(PauseMenuWidget))
	{
		PauseMenuWidget = CreateWidget<UYKPauseMenuWidget>(
			this,
			PauseMenuWidgetClass
		);

		if (!IsValid(PauseMenuWidget))
		{
			return;
		}

		// 버튼 이벤트 연결
		PauseMenuWidget->OnResumeRequested.AddUniqueDynamic(
			this,
			&AYKPlayerController::HandlePauseMenuResume
		);

		PauseMenuWidget->OnLeaveToTitleRequested.AddUniqueDynamic(
			this,
			&AYKPlayerController::HandlePauseMenuLeave
		);

	}

	//누리 서버: 맵 이동(로비 → 경기)하면 엔진이 화면 위젯을 다 내리지만 컨트롤러는 남아서 위젯 포인터가 살아 있음
	//→ 만들어 둔 위젯이 화면에 없으면 다시 올림 (안 하면 안 보이는 메뉴가 입력만 막아 조작이 멈춤)
	if (!PauseMenuWidget->IsInViewport())
	{
		PauseMenuWidget->AddToViewport(150);
	}

	bPauseMenuOpen = true;

	// 진행 중인 행동 정리
	CloseTrapWheel();

	StopSprint();
	StopJump();

	GetWorldTimerManager().ClearTimer(InteractHoldTimer);
	GetWorldTimerManager().ClearTimer(InteractRetryTimer);

	InteractPressTime = -1.0;
	LastInteractCandidate.Reset();

	if (AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>())
	{
		PlayerCharacter->CTS_InteractReleased();
	}

	// 게임 조작 제한
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	// 마우스 표시
	bShowMouseCursor = true;

	// UI 전용 입력
	FInputModeUIOnly InputMode;

	InputMode.SetWidgetToFocus(
		PauseMenuWidget->TakeWidget()
	);

	InputMode.SetLockMouseToViewportBehavior(
		EMouseLockMode::DoNotLock
	);

	SetInputMode(InputMode);

	PauseMenuWidget->SetVisibility(
		ESlateVisibility::Visible
	);
}

//메뉴닫기
void AYKPlayerController::FocusOwnGameViewport()
{
	//FInputModeGameAndUI는 포커스할 위젯을 안 주면 포커스를 그대로 둠 (엔진 PlayerController.cpp SetFocusAndLocking)
	//→ 타이틀 메뉴에 있던 포커스가 남아 키보드가 캐릭터로 안 감. 이 플레이어의 뷰포트로 직접 보냄 (PIE 창 여러 개 대비, 로비 채팅과 같은 방식)
	const ULocalPlayer* OwnLocalPlayer = GetLocalPlayer();
	const TSharedPtr<SViewport> OwnViewport = (OwnLocalPlayer && OwnLocalPlayer->ViewportClient) ? OwnLocalPlayer->ViewportClient->GetGameViewportWidget() : nullptr;
	if (OwnViewport.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(OwnViewport);
	}
}

void AYKPlayerController::ClosePauseMenu()
{
	if (!bPauseMenuOpen)
	{
		return;
	}

	bPauseMenuOpen = false;

	if (IsValid(PauseMenuWidget))
	{
		PauseMenuWidget->SetVisibility(
			ESlateVisibility::Collapsed
		);
	}

	//누리 서버: 로비는 마우스로 로비 UI(준비/시작/채팅)를 눌러야 해서 커서를 보이는 GameAndUI로 되돌림
	//ApplyGameplayInputLock(false)는 경기용이라 커서를 숨기는 GameOnly로 바꿈
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	if (IsValid(LobbyWidget) && LobbyWidget->IsInViewport())
	{
		bShowMouseCursor = true;
		FInputModeGameAndUI LobbyInputMode;
		LobbyInputMode.SetHideCursorDuringCapture(false);
		SetInputMode(LobbyInputMode);
		FocusOwnGameViewport();
		return;
	}

	// 현재 페이즈에 맞는 입력 상태 복구
	ApplyGameplayInputLock(IsGameplayInputLocked());
}

void AYKPlayerController::YKApplyStatus(const FString& StatusName)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	if (StatusName.Equals(TEXT("StunGun"), ESearchCase::IgnoreCase))
	{
		CTS_DebugApplyStatus(EYKStatusEffect::Stunned, true);
		return;
	}
	//이름으로 상태를 찾음. 예: Frozen, Dancing, Stunned, Ragdoll
	const UEnum* StatusEnum = StaticEnum<EYKStatusEffect>();
	const int64 Value = StatusEnum ? StatusEnum->GetValueByNameString(StatusName) : INDEX_NONE;
	if (Value == INDEX_NONE)
	{
		ClientMessage(FString::Printf(TEXT("[DebugStatus] Unknown status: %s"), *StatusName));
		return;
	}
	CTS_DebugApplyStatus(static_cast<EYKStatusEffect>(Value), false);
#endif
}

void AYKPlayerController::CTS_DebugApplyStatus_Implementation(EYKStatusEffect Status, bool bSimulateStunGun)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}
	//앞쪽 4m 안에서 가장 가까운 다른 플레이어를 고르고, 없으면 나에게 검
	APawn* Target = MyPawn;
	float BestDistanceSquared = FMath::Square(400.0f);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Other = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!Other || Other == MyPawn)
		{
			continue;
		}
		const FVector ToOther = Other->GetActorLocation() - MyPawn->GetActorLocation();
		const float DistanceSquared = ToOther.SizeSquared();
		if (DistanceSquared < BestDistanceSquared && FVector::DotProduct(ToOther.GetSafeNormal2D(), MyPawn->GetActorForwardVector()) > 0.0f)
		{
			BestDistanceSquared = DistanceSquared;
			Target = Other;
		}
	}
	if (bSimulateStunGun)
	{
		if (AYKPlayerCharacter* HitCharacter = Cast<AYKPlayerCharacter>(Target))
		{
			HitCharacter->DebugApplyStunGun();
		}
		return;
	}
	if (UYKStatusEffectComponent* TargetStatus = Target->FindComponentByClass<UYKStatusEffectComponent>())
	{
		if (Status == EYKStatusEffect::Ragdoll)
		{
			TargetStatus->ApplyRagdoll(MyPawn->GetActorForwardVector(), 10.0f);
		}
		else
		{
			TargetStatus->ApplyStatus(Status);
		}
	}
#endif
}

//계속하기버튼
void AYKPlayerController::HandlePauseMenuResume()
{
	ClosePauseMenu();
}

//게임 나가기
void AYKPlayerController::HandlePauseMenuLeave()
{
	if (!IsLocalController())
	{
		return;
	}

	// 메뉴 중복 입력 방지
	if (IsValid(PauseMenuWidget))
	{
		PauseMenuWidget->SetIsEnabled(false);
	}

	// 기존 세션 서브시스템의 나가기 기능 사용
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UYKSessionSubsystem* SessionSubsystem =
			GameInstance->GetSubsystem<UYKSessionSubsystem>())
		{
			SessionSubsystem->LeaveRoom();
		}
	}
}

//페이즈입력잠금 희중
void AYKPlayerController::BindStealGameState()
{
	if (!IsLocalController())
	{
		return;
	}

	AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>();

	if (!IsValid(StealGameState))
	{
		return;
	}

	// 입력 잠금 변경 이벤트 구독
	StealGameState->OnGameplayInputLockChanged.AddUniqueDynamic(
		this,
		&AYKPlayerController::HandleGameplayInputLockChanged
	);

	// 페이즈 변경 이벤트 구독
	StealGameState->OnPhaseChanged.AddUniqueDynamic(
		this,
		&AYKPlayerController::HandleStealPhaseChanged
	);

	// 이벤트 구독 전 이미 잠금 상태일 가능성도 처리
	TryShowMatchIntro(StealGameState);
	ApplyGameplayInputLock(IsGameplayInputLocked());

	// 이미 경기 종료 상태라면 결과 화면 표시
	HandleStealPhaseChanged();
}

//이벤트수신함수
void AYKPlayerController::HandleGameplayInputLockChanged()
{
	//누리 서버: ESC 메뉴가 열린 동안 낮/밤이 바뀌면 메뉴 입력 상태(UI 전용, 커서)를 유지함
	//메뉴를 닫을 때 ClosePauseMenu가 그 시점의 잠금 상태로 맞춰 줌
	if (bPauseMenuOpen)
	{
		return;
	}
	ApplyGameplayInputLock(IsGameplayInputLocked());
}

//잠금 상태 확인 함수
bool AYKPlayerController::IsGameplayInputLocked() const
{
	const AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>();

	if (!IsValid(StealGameState))
	{
		return false;
	}

	return StealGameState->IsGameplayInputLocked()
		|| StealGameState->GetCurrentPhase() == EYKPhase::Finished;
}

//실제 입력 잠금 함수
void AYKPlayerController::ApplyGameplayInputLock(bool bLocked)
{
	if (!IsLocalController())
	{
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
		return;
	}

	// 인트로가 열려 있는 동안 작전 UI가 포커스를 가져가지 않게 한다.
	if (IsValid(MatchIntroWidget))
	{
		return;
	}

	// SetIgnore*Input은 누적되므로 같은 페이즈 알림에서 잠금을 더하지 않는다.
	if (bPhaseMovementLockApplied != bLocked)
	{
		bPhaseMovementLockApplied = bLocked;
		SetIgnoreMoveInput(bLocked);
		SetIgnoreLookInput(bLocked);
	}

	if (bLocked)
	{
		// 진행 중인 행동 정리
		StopSprint();
		StopJump();

		GetWorldTimerManager().ClearTimer(InteractHoldTimer);
		InteractPressTime = -1.0;

		if (AYKPlayerCharacter* PlayerCharacter = GetPawn<AYKPlayerCharacter>())
		{
			PlayerCharacter->CTS_InteractReleased();
		}

		// 마우스 커서 표시
		bShowMouseCursor = true;

		// 게임과 UI 입력을 함께 허용
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);

		// 낮 페이즈 UI 표시
		if (IsValid(DayPhaseWidget))
		{
			DayPhaseWidget->SetVisibility(
				ESlateVisibility::Visible
			);
		}

		// 기존 점수 및 시간 HUD 숨김
		if (IsValid(StealHUD))
		{
			StealHUD->SetVisibility(
				ESlateVisibility::Collapsed
			);
		}
	}
	else
	{
		// 마우스 커서 숨김
		bShowMouseCursor = false;

		// 게임 입력 모드 복구
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);

		// 낮 페이즈 UI 숨김
		if (IsValid(DayPhaseWidget))
		{
			DayPhaseWidget->SetVisibility(
				ESlateVisibility::Collapsed
			);
		}

		// 기존 점수 및 시간 HUD 표시
		if (IsValid(StealHUD))
		{
			StealHUD->SetVisibility(
				ESlateVisibility::Visible
			);
		}
	}
}

void AYKPlayerController::CTS_SelectStrategy_Implementation(EYKStrategy NewStrategy)
{
	if (!HasAuthority())
	{
		return;
	}

	// 낮 페이즈 선택 시간인지 확인
	if (!IsGameplayInputLocked())
	{
		return;
	}

	// 유효한 작전인지 확인
	if (NewStrategy != EYKStrategy::Defense &&
		NewStrategy != EYKStrategy::Attack &&
		NewStrategy != EYKStrategy::Farming)
	{
		return;
	}

	// 플레이어 상태 가져오기
	AYKPlayerState* YoinkPlayerState = GetPlayerState<AYKPlayerState>();

	if (!IsValid(YoinkPlayerState))
	{
		return;
	}

	// 작전 저장
	YoinkPlayerState->SetStrategy(NewStrategy);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[Strategy] %s selected strategy: %d"),
		*YoinkPlayerState->GetPlayerName(),
		static_cast<int32>(NewStrategy)
	);
}

void AYKPlayerController::TryShowMatchIntro(AYKStealGameState* StealGameState)
{
    if (!IsLocalController() || !MatchIntroWidgetClass || IsValid(MatchIntroWidget)
        || MatchIntroAttemptedState.Get() == StealGameState
        || StealGameState->GetCurrentPhase() != EYKPhase::NotStarted)
    {
        return;
    }

    MatchIntroAttemptedState = StealGameState;
    MatchIntroWidget = CreateWidget<UYKMatchIntroWidget>(this, MatchIntroWidgetClass);
    if (!MatchIntroWidget)
    {
        return;
    }

    // Use the same viewport layer as the HUD so its Z order also covers the strategy UI.
    MatchIntroWidget->AddToViewport(100);
    if (!MatchIntroWidget->IsInViewport())
    {
        MatchIntroWidget = nullptr;
        return;
    }

    CloseTrapWheel();
    StopSprint();
    StopJump();
    GetWorldTimerManager().ClearTimer(InteractHoldTimer);
    GetWorldTimerManager().ClearTimer(InteractRetryTimer);
    InteractPressTime = -1.0;
    LastInteractCandidate.Reset();

    bShowMouseCursor = false;
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(MatchIntroWidget->TakeWidget());
    SetInputMode(InputMode);
    FlushPressedKeys();
    MatchIntroWidget->StartPlayback();
}

bool AYKPlayerController::RemoveMatchIntro()
{
    if (!IsValid(MatchIntroWidget))
    {
        return false;
    }

    MatchIntroWidget->StopPlayback();
    MatchIntroWidget->RemoveFromParent();
    MatchIntroWidget = nullptr;
    return true;
}

//결과 화면 표시 함수
void AYKPlayerController::HandleStealPhaseChanged()
{
	if (!IsLocalController())
	{
		return;
	}

	AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>();

	if (!IsValid(StealGameState))
	{
		return;
	}

	if (StealGameState->GetCurrentPhase() != EYKPhase::NotStarted && RemoveMatchIntro())
	{
		FlushPressedKeys();
		ApplyGameplayInputLock(IsGameplayInputLocked());
	}

	// 경기 종료 상태인지 확인
	if (StealGameState->GetCurrentPhase() != EYKPhase::Finished)
	{
		return;
	}

	//누리 서버: ESC 메뉴를 연 채로 경기가 끝나면 메뉴를 숨기고 결과 화면을 띄움 (입력은 결과 화면이 정함)
	if (bPauseMenuOpen)
	{
		bPauseMenuOpen = false;
		SetIgnoreMoveInput(false);
		SetIgnoreLookInput(false);
		if (IsValid(PauseMenuWidget))
		{
			PauseMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	CreateResultWidget();
}

//결과 위젯 생성 함수
void AYKPlayerController::CreateResultWidget()
{
	// 이미 생성했다면 중복 생성하지 않음
	if (IsValid(ResultWidget))
	{
		return;
	}

	if (!ResultWidgetClass)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("ResultWidgetClass is missing.")
		);

		return;
	}

	// 결과 위젯 생성
	ResultWidget = CreateWidget<UYKResultWidget>(
		this,
		ResultWidgetClass
	);

	if (!IsValid(ResultWidget))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Failed to create ResultWidget.")
		);

		return;
	}

	// 기존 UI 숨김
	if (IsValid(StealHUD))
	{
		StealHUD->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (IsValid(StealItemHUD))
	{
		StealItemHUD->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (IsValid(DayPhaseWidget))
	{
		DayPhaseWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	// 트랩 휠 종료
	CloseTrapWheel();

	// 결과 화면 표시
	ResultWidget->AddToViewport(100);

	// 게임 입력 잠금
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	// 마우스 커서 표시
	bShowMouseCursor = true;

	// UI 전용 입력 모드
	FInputModeUIOnly InputMode;

	InputMode.SetWidgetToFocus(ResultWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(
		EMouseLockMode::DoNotLock
	);

	SetInputMode(InputMode);

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[ResultUI] Result screen displayed.")
	);
}

// E 키 안내 표시 / 숨김
void AYKPlayerController::SetPickupPromptVisible(bool bVisible)
{
	if (!IsLocalController())
	{
		return;
	}

	UYKStealItemHUDWidget* ItemHUD =
		Cast<UYKStealItemHUDWidget>(StealItemHUD);

	if (IsValid(ItemHUD))
	{
		ItemHUD->SetPickupPromptVisible(bVisible);
	}
}

// G 키 안내 표시 / 숨김
void AYKPlayerController::SetGeneratePromptVisible(bool bVisible)
{
	if (!IsLocalController())
	{
		return;
	}

	UYKStealItemHUDWidget* ItemHUD =
		Cast<UYKStealItemHUDWidget>(StealItemHUD);

	if (IsValid(ItemHUD))
	{
		ItemHUD->SetGeneratePromptVisible(bVisible);
	}
}

//희중
// 경기 종료 후 로비 복귀 요청
void AYKPlayerController::CTS_ReturnToLobby_Implementation()
{
	if (!HasAuthority())
	{
		return;
	}

	// 경기용 GameState 확인
	AYKStealGameState* StealGameState =
		GetWorld()->GetGameState<AYKStealGameState>();

	if (!IsValid(StealGameState))
	{
		return;
	}

	// 경기가 종료된 상태에서만 복귀 허용
	if (StealGameState->GetCurrentPhase() != EYKPhase::Finished)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Result] 아직 경기가 종료되지 않았습니다."));
		return;
	}

	// GameMode 확인
	AYKStealGameMode* StealGameMode =
		GetWorld()->GetAuthGameMode<AYKStealGameMode>();

	if (!IsValid(StealGameMode))
	{
		return;
	}

	// 서버에서 전체 플레이어를 로비로 이동
	StealGameMode->RequestReturnToLobby();
}


//누리 서버
void AYKPlayerController::CTS_StartMatch_Implementation()
{
	if (!HasAuthority()) { return; }

	//시작은 로비에서만
	AYKLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<AYKLobbyGameMode>();
	if (LobbyGameMode == nullptr) { return; }

	//방장만 게임을 시작할 수 있게 작업
	const AYKPlayerState* YoinkPlayerState = GetPlayerState<AYKPlayerState>();
	if (YoinkPlayerState == nullptr || !YoinkPlayerState->IsLeader())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Lobby] 방장만 게임을 시작할 수 있습니다"));
		return;
	}

	LobbyGameMode->TravelToMatch();
}

void AYKPlayerController::CTS_ChangeReady_Implementation(bool bNewReady)
{
	if (!HasAuthority()) { return; }

	//준비는 로비에서만 의미가 있음
	if (GetWorld()->GetAuthGameMode<AYKLobbyGameMode>() == nullptr) { return; }

	AYKPlayerState* YoinkPlayerState = GetPlayerState<AYKPlayerState>();
	if (YoinkPlayerState == nullptr) { return; }

	//방장은 준비 버튼이 없음
	if (YoinkPlayerState->IsLeader()) { return; }

	YoinkPlayerState->ChangeReady(bNewReady);
	UE_LOG(LogTemp, Log, TEXT("[Lobby] %s 준비 상태: %s"), *YoinkPlayerState->GetPlayerName(), bNewReady ? TEXT("준비") : TEXT("대기"));
}

void AYKPlayerController::ToggleReady()
{
	const AYKPlayerState* YoinkPlayerState = GetPlayerState<AYKPlayerState>();
	if (YoinkPlayerState == nullptr) { return; }

	CTS_ChangeReady(!YoinkPlayerState->IsReady());
}

void AYKPlayerController::UpdateMatchMusic()
{
	const AYKStealGameState* StealGameState = GetWorld()->GetGameState<AYKStealGameState>();
	if (!StealGameState)
	{
		return;
	}

	const EYKPhase Phase = StealGameState->GetCurrentPhase();
	const bool bMatchRunning = Phase != EYKPhase::NotStarted && Phase != EYKPhase::Finished;
	//낮(작전)은 서버가 이동을 잠그는 시간. 페이즈 enum 이름 대신 잠금 여부로 낮/밤을 구분함
	const bool bNight = bMatchRunning && !StealGameState->IsGameplayInputLocked();

	//밤 → 낮 또는 밤 → 경기 끝: 종소리 한 번
	if (bWasNight && !bNight && MatchEndBell)
	{
		UGameplayStatics::PlaySound2D(this, MatchEndBell);
	}
	bWasNight = bNight;

	USoundBase* WantedMusic = nullptr;
	if (Phase == EYKPhase::Finished)
	{
		WantedMusic = MatchResultBGM;
	}
	else if (bMatchRunning && !bNight)
	{
		WantedMusic = MatchStrategyBGM;
	}
	else if (bNight)
	{
		const float RemainingSeconds = StealGameState->GetPhaseEndServerTime() - StealGameState->GetServerWorldTimeSeconds();
		//긴박 BGM을 아직 안 넣었으면 기본 BGM을 그대로 틂 (중간에 음악이 끊기지 않게)
		WantedMusic = (RemainingSeconds <= MatchTenseSeconds && MatchTenseBGM) ? MatchTenseBGM.Get() : MatchNightBGM.Get();
	}

	if (WantedMusic == CurrentMatchMusic)
	{
		return;
	}
	CurrentMatchMusic = WantedMusic;

	//곡 바꿀 때 0.5초 동안 서서히 넘어감
	if (IsValid(MatchMusicComponent))
	{
		MatchMusicComponent->FadeOut(0.5f, 0.0f);
	}
	//CreateSound2D는 만들기만 하고 FadeIn이 재생을 시작함. 끝나면(FadeOut 후) 스스로 지워짐
	MatchMusicComponent = WantedMusic ? UGameplayStatics::CreateSound2D(this, WantedMusic, 1.0f, 1.0f, 0.0f, nullptr, false, true) : nullptr;
	if (MatchMusicComponent)
	{
		MatchMusicComponent->FadeIn(0.5f);
	}
}

void AYKPlayerController::ShowVoiceIndicator()
{
	if (IsValid(VoiceIndicatorWidget) && VoiceIndicatorWidget->IsInViewport())
	{
		return;
	}

	VoiceIndicatorWidget = CreateWidget<UYKVoiceIndicatorWidget>(this, UYKVoiceIndicatorWidget::StaticClass());
	if (!VoiceIndicatorWidget)
	{
		return;
	}
	VoiceIndicatorWidget->SetMicTexture(VoiceMicOnTexture);
	VoiceIndicatorWidget->AddToViewport(40);
	//화면 아래 가운데, 바닥에서 24px 위
	VoiceIndicatorWidget->SetAnchorsInViewport(FAnchors(0.5f, 1.0f));
	VoiceIndicatorWidget->SetAlignmentInViewport(FVector2D(0.5f, 1.0f));
	VoiceIndicatorWidget->SetPositionInViewport(FVector2D(0.0f, -24.0f), false);
	VoiceIndicatorWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void AYKPlayerController::OnPlayerTalkingStateChanged(TSharedRef<const FUniqueNetId> TalkerId, bool bIsTalking)
{
	if (!IsLocalController())
	{
		return;
	}

	const FUniqueNetIdRepl TalkerIdRepl(TalkerId);
	if (PlayerState && PlayerState->GetUniqueId() == TalkerIdRepl)
	{
		bLocalVoiceTalking = bIsTalking;
	}
	else if (bIsTalking)
	{
		//각 사람 자기 PlayerState에서 이름을 찾음. 못 찾으면 ID 문자열
		FString TalkerName = TalkerId->ToString();
		if (const AGameStateBase* CurrentGameState = GetWorld()->GetGameState())
		{
			for (const APlayerState* OtherPlayerState : CurrentGameState->PlayerArray)
			{
				if (OtherPlayerState && OtherPlayerState->GetUniqueId() == TalkerIdRepl)
				{
					TalkerName = OtherPlayerState->GetPlayerName();
					break;
				}
			}
		}
		RemoteTalkerNames.Add(TalkerId->ToString(), TalkerName);
	}
	else
	{
		RemoteTalkerNames.Remove(TalkerId->ToString());
	}

	ShowVoiceIndicator();
	if (VoiceIndicatorWidget)
	{
		TArray<FString> Names;
		RemoteTalkerNames.GenerateValueArray(Names);
		VoiceIndicatorWidget->SetRemoteTalkerNames(Names);
		VoiceIndicatorWidget->SetLocalTalking(bLocalVoiceTalking);
	}
}

void AYKPlayerController::FocusLobbyChat()
{
	if (IsValid(LobbyWidget))
	{
		LobbyWidget->FocusChatInput();
	}
}

void AYKPlayerController::CTS_SendChatMessage_Implementation(const FString& Message)
{
	//채팅은 로비에서만 (11/16 결정). 경기 맵에는 로비 GameState가 없어서 여기서 걸러짐
	AYKLobbyGameState* LobbyGameState = GetWorld()->GetGameState<AYKLobbyGameState>();
	if (LobbyGameState == nullptr) { return; }

	LobbyGameState->BroadcastChatMessage(PlayerState, Message);
}

void AYKPlayerController::StartAllVoice()
{
	StartVoice(EYKVoiceChannel::All);
}

void AYKPlayerController::StartTeamVoice()
{
	StartVoice(EYKVoiceChannel::Team);
}

void AYKPlayerController::StartVoice(EYKVoiceChannel NewVoiceChannel)
{
	//채널을 먼저 알리고 말하기 시작. 같은 연결로 가서 보통 채널이 먼저 도착함
	CTS_ChangeVoiceChannel(NewVoiceChannel);
	StartTalking();
}

void AYKPlayerController::StopVoice()
{
	//항상 켜기면 마이크는 그대로 두고 설정한 채널로 돌아감
	if (bAlwaysOnVoice)
	{
		CTS_ChangeVoiceChannel(AlwaysOnVoiceChannel);
		return;
	}

	StopTalking();
	CTS_ChangeVoiceChannel(EYKVoiceChannel::None);
}

void AYKPlayerController::ClientEnableNetworkVoice_Implementation(bool bEnable)
{
	Super::ClientEnableNetworkVoice_Implementation(bEnable);

	//서버는 접속(PostLogin)과 맵 이동(Seamless Travel) 때마다 누르고 말하기라 "꺼"를 보냄 (GameModeBase.cpp 992, 626, 1011)
	//설정 화면은 타이틀에 있어서 여기서 저장된 값을 읽어 다시 켬. 그래야 맵을 옮겨도 항상 켜기가 유지됨
	//누리 서버: 설정에서 말하기 방식 선택을 없애서 항상 누르고 말하기(V 전체 / B 팀)로 고정함
	//예전에 "항상 켜기"를 저장해 둔 사람도 마이크가 계속 켜져 있지 않게 저장값을 더 이상 읽지 않음
}

void AYKPlayerController::PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel)
{
	Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);

	//엔진은 맵 로드가 끝난 뒤에야 재생 컴포넌트를 정리함 (VoiceEngineImpl.cpp 710). 그때는 옛 월드가 이미 지워져서 늦음
	//옛 월드가 살아 있는 지금 말하는 사람을 전부 내림 (VoiceEngineImpl.cpp 392 UnregisterRemoteTalker -> Cleanup)
	//다음 목소리 패킷이 오면 엔진이 새 월드에서 다시 만들어 줌 (VoiceEngineImpl.cpp 542 FindOrAdd, 571 CreateVoiceSynthComponent)
	if (!IsLocalController())
	{
		return;
	}
	if (RemoveMatchIntro())
	{
		FlushPressedKeys();
		if (PendingURL.Contains(TEXT("L_Lobby")))
		{
			bShowMouseCursor = true;
			FInputModeGameAndUI LobbyInputMode;
			LobbyInputMode.SetHideCursorDuringCapture(false);
			SetInputMode(LobbyInputMode);
		}
		else
		{
			SetInputMode(FInputModeGameOnly());
		}
	}

	IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();
	IOnlineVoicePtr VoiceInterface = OnlineSubsystem != nullptr ? OnlineSubsystem->GetVoiceInterface() : nullptr;
	if (VoiceInterface.IsValid())
	{
		VoiceInterface->RemoveAllRemoteTalkers();
	}

	//누리 서버: 말하는 사람이 다 내려졌으니 표시도 비움 (끝 신호가 안 올 수 있음)
	RemoteTalkerNames.Reset();
	bLocalVoiceTalking = false;
}

void AYKPlayerController::ChangeVoiceMode(bool bNewAlwaysOn, EYKVoiceChannel NewAlwaysOnChannel)
{
	bAlwaysOnVoice = bNewAlwaysOn;
	AlwaysOnVoiceChannel = NewAlwaysOnChannel;

	if (bAlwaysOnVoice)
	{
		StartVoice(AlwaysOnVoiceChannel);
		return;
	}

	StopVoice();
}

void AYKPlayerController::CTS_ChangeVoiceChannel_Implementation(EYKVoiceChannel NewVoiceChannel)
{
	AYKPlayerState* TalkerPlayerState = GetPlayerState<AYKPlayerState>();
	if (TalkerPlayerState == nullptr) { return; }

	TalkerPlayerState->ChangeVoiceChannel(NewVoiceChannel);

	//팀 대화면 상대 팀 컨트롤러의 음소거 목록에 나를 넣음
	//서버는 말소리를 사람마다 보내기 전에 이 목록을 확인함 (NetConnection.cpp 5146~5157)
	const bool bBlockEnemies = NewVoiceChannel == EYKVoiceChannel::Team;
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		APlayerController* ListenerPlayerController = Iterator->Get();
		if (ListenerPlayerController == nullptr || ListenerPlayerController == this) { continue; }

		const AYKPlayerState* ListenerPlayerState = ListenerPlayerController->GetPlayerState<AYKPlayerState>();
		if (ListenerPlayerState == nullptr || ListenerPlayerState->GetTeamId() == TalkerPlayerState->GetTeamId()) { continue; }

		if (bBlockEnemies)
		{
			ListenerPlayerController->GameplayMutePlayer(TalkerPlayerState->GetUniqueId());
		}
		else
		{
			ListenerPlayerController->GameplayUnmutePlayer(TalkerPlayerState->GetUniqueId());
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Voice] %s 말하기 채널: %s"), *TalkerPlayerState->GetPlayerName(), *UEnum::GetValueAsString(NewVoiceChannel));
}

void AYKPlayerController::YKApplyTrap(const FString& TrapName)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	const bool bBear = TrapName.Equals(TEXT("BearTrap"), ESearchCase::IgnoreCase);
	if (!bBear && !TrapName.Equals(TEXT("StickyTrap"), ESearchCase::IgnoreCase))
	{
		ClientMessage(TEXT("YKApplyTrap BearTrap 또는 YKApplyTrap StickyTrap"));
		return;
	}
	CTS_DebugApplyTrap(bBear);
#endif
}

void AYKPlayerController::CTS_DebugApplyTrap_Implementation(bool bBearTrap)
{
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}
	//상태이상 테스트 명령과 같은 기준으로 앞쪽 4m 안의 가장 가까운 다른 플레이어를 고르고, 없으면 나에게 검
	APawn* Target = MyPawn;
	float BestDistanceSquared = FMath::Square(400.0f);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Other = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!Other || Other == MyPawn)
		{
			continue;
		}
		const FVector ToOther = Other->GetActorLocation() - MyPawn->GetActorLocation();
		const float DistanceSquared = ToOther.SizeSquared();
		if (DistanceSquared < BestDistanceSquared && FVector::DotProduct(ToOther.GetSafeNormal2D(), MyPawn->GetActorForwardVector()) > 0.0f)
		{
			BestDistanceSquared = DistanceSquared;
			Target = Other;
		}
	}
	//기획 V2 기준: 곰덫 3초 이동 불가, 끈끈이 덫 3초 감속(감속 정도는 기획에 없어 50%로 둠)
	if (AYKPlayerCharacter* TargetCharacter = Cast<AYKPlayerCharacter>(Target))
	{
		TargetCharacter->ApplyTrapEffect(bBearTrap ? EYKTrapEffect::Rooted : EYKTrapEffect::Slowed, 3.0f, 0.5f);
	}
#endif
}
