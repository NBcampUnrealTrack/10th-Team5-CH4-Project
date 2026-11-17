#include "Level/Windows/YKWindowInteraction.h"

#include "Level/Windows/YKFoldingWindow.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AYKWindowInteractionRelay::AYKWindowInteractionRelay()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetReplicateMovement(false);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .05f;
	static ConstructorHelpers::FObjectFinder<UInputAction> Interact(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Interact.IA_Interact"));
	SourceInteractAction = Interact.Object;
}

bool AYKWindowInteractionRelay::EnsureLocalInput(APlayerController* PC)
{
	if (!PC->IsLocalController() || !PC->GetLocalPlayer() || !PC->PlayerInput || !SourceInteractAction) return false;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Subsystem) return false;
	if (!WindowAction)
	{
		InteractionKeys = Subsystem->QueryKeysMappedToAction(SourceInteractAction);
		if (InteractionKeys.IsEmpty()) return false;
		// 기존 IA_Interact 에셋은 수정하지 않는다. 같은 키만 사용하는 임시 액션을 만든다.
		WindowAction = NewObject<UInputAction>(this, TEXT("WindowInteractAction"));
		WindowAction->ValueType = EInputActionValueType::Boolean;
		WindowAction->bConsumeInput = true;
		WindowContext = NewObject<UInputMappingContext>(this, TEXT("WindowOnlyContext"));
		for (const FKey& Key : InteractionKeys) WindowContext->MapKey(WindowAction, Key);
		WindowInput = NewObject<UEnhancedInputComponent>(this, TEXT("WindowInput"));
		WindowInput->Priority = 1;
		WindowInput->bBlockInput = false;
		WindowInput->RegisterComponent();
		WindowInput->BindAction(WindowAction, ETriggerEvent::Started, this, &AYKWindowInteractionRelay::OnWindowPressed);
		WindowInput->BindAction(WindowAction, ETriggerEvent::Completed, this, &AYKWindowInteractionRelay::OnWindowReleased);
		WindowInput->BindAction(WindowAction, ETriggerEvent::Canceled, this, &AYKWindowInteractionRelay::OnWindowReleased);
		PC->PushInputComponent(WindowInput);
	}
	return true;
}

void AYKWindowInteractionRelay::SetContextActive(APlayerController* PC, bool bActive)
{
	if (bContextActive == bActive || !WindowContext || !PC->GetLocalPlayer()) return;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Subsystem) return;
	FModifyContextOptions Options;
	// 누른 채 창문에 접근하거나 창문을 떠났을 때 아이템 입력이 갑자기 발생하지 않게 한다.
	Options.bIgnoreAllPressedKeysUntilRelease = true;
	if (bActive) Subsystem->AddMappingContext(WindowContext, 100, Options);
	else Subsystem->RemoveMappingContext(WindowContext, Options);
	bContextActive = bActive;
}

void AYKWindowInteractionRelay::RefreshFocus(APlayerController* PC)
{
	if (bWindowKeyHeld) return;
	APawn* Pawn = PC->GetPawn();
	AYKFoldingWindow* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	if (Pawn)
	{
		for (TActorIterator<AYKFoldingWindow> It(GetWorld()); It; ++It)
		{
			const float Distance = It->DistanceSquaredToOpening(Pawn->GetActorLocation());
			if (Distance < BestDistance && It->CanInteract(Pawn))
			{
				Best = *It;
				BestDistance = Distance;
			}
		}
	}
	if (Best != FocusedWindow)
	{
		if (IsValid(FocusedWindow)) FocusedWindow->SetLocalFocusHighlight(false);
		FocusedWindow = Best;
		if (FocusedWindow) FocusedWindow->SetLocalFocusHighlight(true);
	}
	if (Best && !bContextActive)
	{
		// 이미 시작한 줍기·내려놓기 입력은 원래 시스템이 끝까지 처리한다.
		for (const FKey& Key : InteractionKeys) if (PC->IsInputKeyDown(Key)) return;
	}
	SetContextActive(PC, Best != nullptr);
}

void AYKWindowInteractionRelay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		if (HasAuthority()) Destroy();
		return;
	}
	if (PC->IsLocalController() && IsValid(PendingWindow))
	{
		AYKFoldingWindow* Window = PendingWindow;
		PendingWindow = nullptr;
		ServerRequestWindow(Window);
	}
	if (EnsureLocalInput(PC)) RefreshFocus(PC);
}

void AYKWindowInteractionRelay::OnWindowPressed()
{
	if (!bContextActive || bWindowKeyHeld || !IsValid(FocusedWindow)) return;
	bWindowKeyHeld = true;
	TryInteractWithWindow(FocusedWindow);
}

void AYKWindowInteractionRelay::TryInteractWithWindow(AYKFoldingWindow* Window)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	// 다음 게임 틱에서 전송한다. 편집기 스크립트의 '강제 로컬 실행' 가드 안에서 RPC가 실행되는 것도 방지한다.
	if (PC && PC->IsLocalController() && IsValid(Window)) PendingWindow = Window;
}

void AYKWindowInteractionRelay::OnWindowReleased()
{
	bWindowKeyHeld = false;
}

void AYKWindowInteractionRelay::ServerRequestWindow_Implementation(AYKFoldingWindow* Window)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	const double Now = GetWorld()->GetTimeSeconds();
	if (!PC || Now - LastServerRequestTime < .15) return;
	LastServerRequestTime = Now;
	// 거리·시선·상태·통과 중 여부는 클라이언트 값을 믿지 않고 서버 창문이 다시 검사한다.
	const bool bAccepted = IsValid(Window) && PC->GetPawn() && Window->RequestToggle(PC->GetPawn());
	UE_LOG(LogTemp, Verbose, TEXT("[FoldingWindow] Relay owner=%s pawn=%s window=%s accepted=%d"),
		*GetNameSafe(PC), *GetNameSafe(PC->GetPawn()), *GetNameSafe(Window), bAccepted);
	ClientInteractionResult(bAccepted);
}

void AYKWindowInteractionRelay::ClientInteractionResult_Implementation(bool bAccepted)
{
	UE_LOG(LogTemp, Verbose, TEXT("[FoldingWindow] Interaction %s"), bAccepted ? TEXT("accepted") : TEXT("rejected"));
}

void AYKWindowInteractionRelay::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()); PC && PC->IsLocalController())
	{
		SetContextActive(PC, false);
		if (WindowInput) PC->PopInputComponent(WindowInput);
	}
	if (IsValid(FocusedWindow)) FocusedWindow->SetLocalFocusHighlight(false);
	Super::EndPlay(EndPlayReason);
}

void AYKWindowInteractionRelay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKWindowInteractionRelay, SourceInteractAction);
}

AYKWindowInteractionManager::AYKWindowInteractionManager()
{
	bReplicates = false;
	bNetLoadOnClient = false;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .5f;
	RelayClass = AYKWindowInteractionRelay::StaticClass();
	static ConstructorHelpers::FObjectFinder<UInputAction> Interact(TEXT("/Game/AYoink/Characters/Inputs/Actions/IA_Interact.IA_Interact"));
	SourceInteractAction = Interact.Object;
}

void AYKWindowInteractionManager::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) SetActorTickEnabled(false);
	else Tick(0);
}

void AYKWindowInteractionManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !RelayClass) return;
	for (auto It = Relays.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			if (AYKWindowInteractionRelay* Relay = It.Value().Get()) Relay->Destroy();
			It.RemoveCurrent();
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || (Relays.Contains(PC) && Relays[PC].IsValid())) continue;
		// 중계 액터의 Owner를 접속한 컨트롤러로 지정해야 전용 서버에 RPC를 보낼 수 있다.
		AYKWindowInteractionRelay* Relay = GetWorld()->SpawnActorDeferred<AYKWindowInteractionRelay>(RelayClass, FTransform::Identity, PC, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Relay)
		{
			Relay->SourceInteractAction = SourceInteractAction;
			Relay->FinishSpawning(FTransform::Identity);
			Relays.Add(PC, Relay);
		}
	}
}
