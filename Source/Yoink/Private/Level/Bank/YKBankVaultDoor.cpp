#include "Level/Bank/YKBankVaultDoor.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Core/YKDataTables.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float UnlockEnd = 0.34f;
}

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
	WheelAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("VaultWheelAudio"));
	WheelAudio->SetupAttachment(HandlePivot);
	LeafAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("VaultLeafAudio"));
	LeafAudio->SetupAttachment(LeafPivot);
	for (UAudioComponent* Audio : {WheelAudio.Get(), LeafAudio.Get()})
	{
		Audio->bAutoActivate = false;
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides.bAttenuate = true;
		Audio->AttenuationOverrides.bSpatialize = true;
		Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(180.0f, 0.0f, 0.0f);
		Audio->AttenuationOverrides.FalloffDistance = 1400.0f;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> WheelAsset(TEXT("/Game/AYoink/Maps/Sound/S_BankVaultWheel.S_BankVaultWheel"));
	static ConstructorHelpers::FObjectFinder<USoundBase> DoorAsset(TEXT("/Game/AYoink/Maps/Sound/S_BankVaultDoor.S_BankVaultDoor"));
	WheelTurnSound = WheelAsset.Object;
	LeafOpenSound = DoorAsset.Object;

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

bool AYKBankVaultDoor::CanInteract(APawn* Interactor) const
{
	const AYKStealGameState* StealGameState = GetWorld() ? GetWorld()->GetGameState<AYKStealGameState>() : nullptr;
	const EYKPhase Phase = StealGameState ? StealGameState->GetCurrentPhase() : EYKPhase::NotStarted;
	return (Phase == EYKPhase::ThirdDay || Phase == EYKPhase::ThirdNight) && Super::CanInteract(Interactor);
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
	const float HandleProgress = FMath::SmoothStep(0.0f, UnlockEnd, Alpha);
	const float LeafProgress = FMath::SmoothStep(UnlockEnd, 1.0f, Alpha);
	HandlePivot->SetRelativeRotation(FRotator(0, 0, HandleTurnDegrees * HandleProgress));
	LeafPivot->SetRelativeRotation(FRotator(0, OpenAngle * LeafProgress, 0));
	PlayOpeningSounds(Alpha);
}

void AYKBankVaultDoor::PlayOpeningSounds(float Alpha)
{
	if (!HasActorBegunPlay() || GetNetMode() == NM_DedicatedServer || !IsOpen() || WindowState.Revision == 0)
	{
		return;
	}
	// 애니메이션과 같은 시간축을 사용하고, 한 번 열리는 동안 각 효과음을 한 번만 재생한다.
	if (AudioRevision != WindowState.Revision)
	{
		AudioRevision = WindowState.Revision;
		OpeningAudioPhase = EOpeningAudioPhase::None;
	}
	if (Alpha <= 0.0f || (Alpha >= 0.999f && OpeningAudioPhase == EOpeningAudioPhase::None))
	{
		return;
	}
	if (Alpha <= UnlockEnd && OpeningAudioPhase == EOpeningAudioPhase::None)
	{
		OpeningAudioPhase = EOpeningAudioPhase::Wheel;
		if (WheelTurnSound)
		{
			WheelAudio->SetSound(WheelTurnSound);
			WheelAudio->Play();
		}
	}
	else if (Alpha > UnlockEnd && OpeningAudioPhase != EOpeningAudioPhase::Leaf)
	{
		OpeningAudioPhase = EOpeningAudioPhase::Leaf;
		// 문짝이 움직이는 순간 손잡이 재생을 즉시 중지한다.
		WheelAudio->SetSound(nullptr);
		if (LeafOpenSound)
		{
			LeafAudio->SetSound(LeafOpenSound);
			LeafAudio->Play();
		}
	}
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
