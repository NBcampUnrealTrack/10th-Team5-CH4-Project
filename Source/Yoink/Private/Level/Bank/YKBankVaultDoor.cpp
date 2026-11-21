#include "Level/Bank/YKBankVaultDoor.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AYKBankVaultDoor::AYKBankVaultDoor()
{
	WindowWidth = 220.0f;
	WindowHeight = 300.0f;
	FrameThickness = 5.0f;
	OpenAngle = 88.0f;
	OpenDuration = 1.45f;
	InteractionDistance = 205.0f;
	LeafPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VaultLeafPivot"));
	LeafPivot->SetupAttachment(WindowRoot);
	HandlePivot = CreateDefaultSubobject<USceneComponent>(TEXT("VaultHandlePivot"));
	HandlePivot->SetupAttachment(LeafPivot);

	// The original plate, ring, bolts and handle use fewer than 24 components per door.
	for (int32 Index = 0; Index < 24; ++Index)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("VaultPiece_%02d"),Index));
		Part->SetupAttachment(LeafPivot);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		PieceComponents.Add(Part);
	}
}

void AYKBankVaultDoor::ConfigureGeometry()
{
	LeafPivot->SetRelativeLocation(HingeOffset);
	HandlePivot->SetRelativeLocation(HandleOffset - HingeOffset);
	PassageBlocker->SetBoxExtent(FVector(FrameDepth * 0.6f, WindowWidth * 0.5f, WindowHeight * 0.5f));
	for (int32 Index = 0; Index < PieceComponents.Num(); ++Index)
	{
		UStaticMeshComponent* Part = PieceComponents[Index];
		if (!Pieces.IsValidIndex(Index))
		{
			Part->SetStaticMesh(nullptr);
			continue;
		}
		const FYKVaultDoorPiece& Piece = Pieces[Index];
		USceneComponent* Pivot = Piece.bOnHandle ? HandlePivot.Get() : LeafPivot.Get();
		if (Part->GetAttachParent() != Pivot)
		{
			Part->AttachToComponent(Pivot, FAttachmentTransformRules::KeepRelativeTransform);
		}
		FTransform Relative = Piece.ClosedTransform;
		Relative.AddToTranslation(-(Piece.bOnHandle ? HandleOffset : HingeOffset));
		Part->SetStaticMesh(Piece.Mesh);
		Part->SetRelativeTransform(Relative);
		Part->SetCastShadow(Piece.bCastShadow);
		for (int32 Slot = 0; Slot < Piece.Materials.Num(); ++Slot)
		{
			Part->SetMaterial(Slot, Piece.Materials[Slot]);
		}
	}
}

void AYKBankVaultDoor::ApplyOpeningPose(float Alpha)
{
	// Open: unlock first, then swing. Close: the same curve in reverse.
	constexpr float UnlockEnd = 0.34f;
	const float HandleProgress = FMath::SmoothStep(0.0f, UnlockEnd, Alpha);
	const float LeafProgress = FMath::SmoothStep(UnlockEnd, 1.0f, Alpha);
	HandlePivot->SetRelativeRotation(FRotator(0, 0, HandleTurnDegrees * HandleProgress));
	LeafPivot->SetRelativeRotation(FRotator(0, OpenAngle * LeafProgress, 0));
}

float AYKBankVaultDoor::GetClearOpeningHeight() const
{
	return WindowHeight;
}

FVector AYKBankVaultDoor::InteractionFocusPoint() const
{
	// The wheel is the target while locked. When open, the player can close from either approach.
	return IsOpen() ? GetActorLocation() : HandlePivot->GetComponentLocation();
}

float AYKBankVaultDoor::DistanceSquaredToOpening(const FVector& WorldPoint) const
{
	return FVector::DistSquared(WorldPoint, InteractionFocusPoint());
}

void AYKBankVaultDoor::SetLocalFocusHighlight(bool bFocused)
{
	for (int32 Index = 0; Index < FMath::Min(PieceComponents.Num(),Pieces.Num()); ++Index)
	{
		if (Pieces[Index].bOnHandle)
		{
			PieceComponents[Index]->SetCustomDepthStencilValue(1);
			PieceComponents[Index]->SetRenderCustomDepth(bFocused);
		}
	}
}
