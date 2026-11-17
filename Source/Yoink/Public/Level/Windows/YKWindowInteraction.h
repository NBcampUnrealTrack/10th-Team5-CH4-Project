#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "YKWindowInteraction.generated.h"

class AYKFoldingWindow;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;

// 서버가 각 PlayerController를 Owner로 지정한다. 그래서 창문 RPC가 실제 소유 클라이언트에서 서버로 전달된다.
UCLASS(Blueprintable, NotPlaceable)
class YOINK_API AYKWindowInteractionRelay : public AActor
{
	GENERATED_BODY()
public:
	AYKWindowInteractionRelay();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadOnly, Category="Window|Input") TObjectPtr<UInputAction> SourceInteractAction;
	UPROPERTY(BlueprintReadOnly, Category="Window|Input") TObjectPtr<AYKFoldingWindow> FocusedWindow;
	// 로컬 UI 등에서 호출해도 C++ RPC 전송 함수를 거쳐 서버 검증을 받는다.
	UFUNCTION(BlueprintCallable, Category="Window|Input") void TryInteractWithWindow(AYKFoldingWindow* Window);
	UFUNCTION(Server, Reliable) void ServerRequestWindow(AYKFoldingWindow* Window);
	UFUNCTION(Client, Reliable) void ClientInteractionResult(bool bAccepted);

private:
	UPROPERTY(Transient) TObjectPtr<UEnhancedInputComponent> WindowInput;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WindowAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> WindowContext;
	UPROPERTY(Transient) TObjectPtr<AYKFoldingWindow> PendingWindow;
	TArray<FKey> InteractionKeys;
	bool bContextActive = false;
	bool bWindowKeyHeld = false;
	double LastServerRequestTime = -100.0;
	bool EnsureLocalInput(APlayerController* PC);
	void RefreshFocus(APlayerController* PC);
	void SetContextActive(APlayerController* PC, bool bActive);
	void OnWindowPressed();
	void OnWindowReleased();
};

// L_Match에 하나 배치하면 입력 중계를 준비한다. 기존 GameMode·캐릭터·컨트롤러 파일은 수정하지 않는다.
UCLASS(Blueprintable)
class YOINK_API AYKWindowInteractionManager : public AActor
{
	GENERATED_BODY()
public:
	AYKWindowInteractionManager();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Input") TObjectPtr<UInputAction> SourceInteractAction;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Input") TSubclassOf<AYKWindowInteractionRelay> RelayClass;
private:
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AYKWindowInteractionRelay>> Relays;
};
