#pragma once

#include "Level/Windows/YKFoldingWindow.h"
#include "YKBankVaultDoor.generated.h"

class UAudioComponent;
class USoundBase;

// The existing vault art is stored in closed-door space. No mesh imports are needed.
USTRUCT(BlueprintType)
struct FYKVaultDoorPiece
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TObjectPtr<UMaterialInterface>> Materials;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FTransform ClosedTransform;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOnHandle = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCastShadow = true;
};

// Reuses the existing interaction relay and server-replicated opening state.
UCLASS(Blueprintable)
class YOINK_API AYKBankVaultDoor : public AYKFoldingWindow
{
	GENERATED_BODY()

public:
	AYKBankVaultDoor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Vault") TObjectPtr<USceneComponent> LeafPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Vault") TObjectPtr<USceneComponent> HandlePivot;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vault") FVector HingeOffset = FVector(8,105,0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vault") FVector HandleOffset = FVector(49,0,0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vault", meta=(ClampMin="30",ClampMax="180")) float HandleTurnDegrees = 90.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vault") TArray<FYKVaultDoorPiece> Pieces;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vault|Audio") TObjectPtr<USoundBase> WheelTurnSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Vault|Audio") TObjectPtr<USoundBase> LeafOpenSound;

	virtual float GetClearOpeningHeight() const override;
	virtual void SetLocalFocusHighlight(bool bFocused) override;
	virtual float DistanceSquaredToOpening(const FVector& WorldPoint) const override;

	//3일차 낮·밤에만 열고 닫을 수 있음. 페이즈는 복제돼서 클라이언트 상호작용 표시도 같이 막힘
	virtual bool CanInteract(APawn* Interactor) const override;

private:
	enum class EOpeningAudioPhase : uint8 { None, Wheel, Leaf };

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PieceComponents;
	UPROPERTY(VisibleAnywhere, Category="Vault|Audio") TObjectPtr<UAudioComponent> WheelAudio;
	UPROPERTY(VisibleAnywhere, Category="Vault|Audio") TObjectPtr<UAudioComponent> LeafAudio;
	int32 AudioRevision = INDEX_NONE;
	EOpeningAudioPhase OpeningAudioPhase = EOpeningAudioPhase::None;

	virtual void ConfigureGeometry() override;
	virtual void ApplyOpeningPose(float Alpha) override;
	virtual FVector InteractionFocusPoint() const override;
	void PlayOpeningSounds(float Alpha);
};
