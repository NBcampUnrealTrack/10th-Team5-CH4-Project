#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YKFoldingWindow.generated.h"

class UBoxComponent;
class UMaterialInterface;
class USceneComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

// 열린 상태와 서버 시각을 한 묶음으로 복제한다. 늦게 접속해도 같은 위치를 계산할 수 있다.
USTRUCT(BlueprintType)
struct FYKFoldingWindowState
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) bool bOpen = false;
	UPROPERTY(BlueprintReadOnly) float FromAlpha = 0.0f;
	UPROPERTY(BlueprintReadOnly) float StartServerTime = 0.0f;
	UPROPERTY(BlueprintReadOnly) int32 Revision = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYKWindowStateChanged, bool, bOpen);

// +X가 건물 바깥, Y가 창문 폭이다. 액터 위치는 기존 창문 개구부의 중심에 맞춘다.
UCLASS(Blueprintable)
class YOINK_API AYKFoldingWindow : public AActor
{
	GENERATED_BODY()
public:
	AYKFoldingWindow();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Window|Components") TObjectPtr<USceneComponent> WindowRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Window|Components") TObjectPtr<USceneComponent> UpperPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Window|Components") TObjectPtr<USceneComponent> LowerPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Window|Components") TObjectPtr<UBoxComponent> PassageBlocker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Size", meta=(ClampMin="100", Units="cm")) float WindowWidth = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Size", meta=(ClampMin="180", Units="cm")) float WindowHeight = 300.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Size", meta=(ClampMin="4", ClampMax="16", Units="cm")) float FrameThickness = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Size", meta=(ClampMin="6", ClampMax="30", Units="cm")) float FrameDepth = 14.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Motion", meta=(ClampMin="45", ClampMax="89", Units="deg")) float OpenAngle = 72.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Motion", meta=(ClampMin="0.15", Units="s")) float OpenDuration = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Motion") bool bInitiallyOpen = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Interaction", meta=(ClampMin="80", ClampMax="450", Units="cm")) float InteractionDistance = 250.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Interaction", meta=(ClampMin="-1", ClampMax="1")) float MinimumFacingDot = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Appearance") TObjectPtr<UStaticMesh> FrameMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Appearance") TObjectPtr<UStaticMesh> HingeMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Appearance") TObjectPtr<UMaterialInterface> FrameMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Appearance") TObjectPtr<UMaterialInterface> GlassMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Appearance") TObjectPtr<UMaterialInterface> HardwareMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Audio") TObjectPtr<USoundBase> WindowMotionSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window|Audio") TObjectPtr<USoundAttenuation> WindowSoundAttenuation;

	UPROPERTY(ReplicatedUsing=OnRep_WindowState, BlueprintReadOnly, Category="Window|State") FYKFoldingWindowState WindowState;
	UPROPERTY(BlueprintAssignable, Category="Window|Events") FYKWindowStateChanged OnOpenStateChanged;

	UFUNCTION(BlueprintPure, Category="Window") bool IsOpen() const { return WindowState.bOpen; }
	UFUNCTION(BlueprintPure, Category="Window") bool IsAnimating() const;
	UFUNCTION(BlueprintPure, Category="Window") float GetOpenAlpha() const;
	UFUNCTION(BlueprintPure, Category="Window") virtual float GetClearOpeningHeight() const;
	UFUNCTION(BlueprintPure, Category="Window") virtual bool CanInteract(APawn* Interactor) const;
	UFUNCTION(BlueprintPure, Category="Window") bool IsPassageOccupied() const;
	// 소유하지 않은 창문에 직접 RPC를 보내지 않고, 플레이어 소유 중계 액터가 서버에서 호출한다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Window") virtual bool RequestToggle(APawn* Interactor);
	// 연출·검증용 서버 API다. 클라이언트에서 호출해도 상태를 변경하지 않는다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Window") bool SetWindowOpen(bool bOpen);
	UFUNCTION(BlueprintCallable, Category="Window") virtual void SetLocalFocusHighlight(bool bFocused);
	UFUNCTION(BlueprintCallable, CallInEditor, Category="Window") void RebuildWindow();
	virtual float DistanceSquaredToOpening(const FVector& WorldPoint) const;

protected:
	UFUNCTION() void OnRep_WindowState();
	bool MeetsInteractionRequirements(APawn* Interactor, bool bYieldToNearbyPickup) const;
	bool CanSeeInteractionPoint(APawn* Interactor, const FVector& Target) const;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FixedFrame;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> UpperFrame;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> LowerFrame;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> UpperHinges;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> MiddleHinges;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rollers;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> UpperGlass;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LowerGlass;
	float LastAppliedAlpha = -1.0f;
	float ServerTime() const;
	virtual void ConfigureGeometry();
	virtual void ApplyOpeningPose(float Alpha);
	virtual FVector InteractionFocusPoint() const { return GetActorLocation(); }
	void ApplyPose(float Alpha);
	UStaticMeshComponent* MakePart(FName Name, USceneComponent* Parent);
	void SizePart(UStaticMeshComponent* Part, const FVector& Center, const FVector& Size, UMaterialInterface* Material, bool bSolid);
};
