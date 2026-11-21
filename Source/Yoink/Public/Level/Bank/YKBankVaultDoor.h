#pragma once

#include "Level/Windows/YKFoldingWindow.h"
#include "YKBankVaultDoor.generated.h"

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

	virtual float GetClearOpeningHeight() const override;
	virtual void SetLocalFocusHighlight(bool bFocused) override;
	virtual float DistanceSquaredToOpening(const FVector& WorldPoint) const override;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PieceComponents;

	virtual void ConfigureGeometry() override;
	virtual void ApplyOpeningPose(float Alpha) override;
	virtual FVector InteractionFocusPoint() const override;
};
