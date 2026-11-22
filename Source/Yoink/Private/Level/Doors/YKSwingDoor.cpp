#include "Level/Doors/YKSwingDoor.h"

#include "AI/Police/YKAIPoliceCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName PartNames[] = {TEXT("Slab"), TEXT("HingeStile"), TEXT("LatchStile"),
		TEXT("TopRail"), TEXT("MiddleRail"), TEXT("BottomRail"), TEXT("UpperInset"), TEXT("LowerInset"),
		TEXT("ExteriorPull"), TEXT("InteriorPull"), TEXT("UpperHinge"), TEXT("LowerHinge")};
	constexpr int32 PartsPerLeaf = UE_ARRAY_COUNT(PartNames);
	constexpr float OpenWithoutFacingReach = 100.0f;
	constexpr float CloseWithoutFacingReach = 190.0f;
	constexpr float ClosePriorityReach = 120.0f;
	constexpr float CloseRequestLifetime = 1.5f;
	constexpr float FacingDoorForPickupPriority = 0.35f;
}

AYKSwingDoor::AYKSwingDoor()
{
	FrameThickness = 5.0f;
	FrameDepth = 14.0f;
	OpenAngle = 89.0f;
	OpenDuration = 0.65f;
	InteractionDistance = 230.0f;
	DoorAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("DoorAudio"));
	DoorAudio->SetupAttachment(WindowRoot);
	DoorAudio->bAutoActivate = false;
	DoorAudio->bOverrideAttenuation = true;
	DoorAudio->AttenuationOverrides.bAttenuate = true;
	DoorAudio->AttenuationOverrides.bSpatialize = true;
	DoorAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(180.0f, 0.0f, 0.0f);
	DoorAudio->AttenuationOverrides.FalloffDistance = 1400.0f;
	static ConstructorHelpers::FObjectFinder<USoundBase> DoorOpenAsset(TEXT("/Game/AYoink/Maps/Sound/S_DoorOpen.S_DoorOpen"));
	static ConstructorHelpers::FObjectFinder<USoundBase> DoorCloseAsset(TEXT("/Game/AYoink/Maps/Sound/S_DoorClose.S_DoorClose"));
	OpenSound = DoorOpenAsset.Object;
	CloseSound = DoorCloseAsset.Object;
	for (int32 Leaf = 0; Leaf < 2; ++Leaf)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("DoorPivot_%d"), Leaf));
		Pivot->SetupAttachment(WindowRoot);
		DoorPivots.Add(Pivot);
		for (const FName PartName : PartNames)
		{
			UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Door_%d_%s"), Leaf, *PartName.ToString()));
			Part->SetupAttachment(Pivot);
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetGenerateOverlapEvents(false);
			Part->SetCanEverAffectNavigation(false);
			DoorParts.Add(Part);
		}
	}
}

void AYKSwingDoor::BeginPlay()
{
	Super::BeginPlay();
	OnOpenStateChanged.AddDynamic(this, &AYKSwingDoor::HandleDoorStateChanged);
	if (HasAuthority())
	{
		CheckPoliceApproach();
		GetWorldTimerManager().SetTimer(PoliceApproachTimer, this, &AYKSwingDoor::UpdateDoorAccess, 0.15f, true);
	}
}

void AYKSwingDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PoliceApproachTimer);
	Super::EndPlay(EndPlayReason);
}

void AYKSwingDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !IsOpen() && !IsAnimating())
	{
		bOpenedForPolice = false;
		PoliceClearSince = -1.0;
	}
}

bool AYKSwingDoor::OpenForPolice()
{
	if (!HasAuthority())
	{
		return false;
	}
	PoliceClearSince = -1.0;
	//플레이어가 열어 둔 문은 경찰 문으로 바꾸지 않아서 저절로 닫히지 않음
	if (IsOpen())
	{
		return true;
	}
	if (!SetWindowOpen(true))
	{
		return false;
	}
	bOpenedForPolice = true;
	return true;
}

void AYKSwingDoor::CheckPoliceApproach()
{
	//문은 경찰 쪽에서 OpenForPolice로 열고, 여기서는 경찰이 연 문을 경찰이 떠난 뒤 닫기만 함
	if (!HasAuthority() || !bOpenedForPolice || !IsOpen() || IsAnimating())
	{
		return;
	}
	if (IsPoliceInApproach())
	{
		PoliceClearSince = -1.0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (PoliceClearSince < 0.0)
	{
		PoliceClearSince = Now;
	}
	if (Now - PoliceClearSince >= PoliceCloseDelay)
	{
		// The shared collision guard refuses to close while a pawn occupies the opening.
		SetWindowOpen(false);
	}
}

void AYKSwingDoor::HandleDoorStateChanged(bool bOpen)
{
	// 초기 상태를 적용할 때는 조용히 두고, 복제된 실제 전환에 맞춰 각 클라이언트에서 재생한다.
	if (GetNetMode() != NM_DedicatedServer && WindowState.Revision > 0 && IsAnimating())
	{
		if (USoundBase* Sound = bOpen ? OpenSound.Get() : CloseSound.Get())
		{
			DoorAudio->SetSound(Sound);
			DoorAudio->Play();
		}
	}
	if (!HasAuthority())
	{
		return;
	}
	PoliceClearSince = -1.0;
	PendingCloseUntil = -1.0;
	// A fresh opening from rest is manual unless OpenForPolice claims it after this callback.
	// A safety reversal partway through closing retains the previous ownership.
	if (bOpen && WindowState.FromAlpha <= KINDA_SMALL_NUMBER)
	{
		bOpenedForPolice = false;
	}
}

bool AYKSwingDoor::CanInteract(APawn* Interactor) const
{
	if (!IsValid(Interactor)) return false;
	const FTransform DoorTransform = GetActorTransform();
	const FVector Position = Interactor->GetActorLocation();
	const FVector Local = DoorTransform.InverseTransformPosition(Position);
	const FVector Eyes = DoorTransform.InverseTransformPosition(Interactor->GetPawnViewLocation());
	const float Side = WindowWidth * .5f - 15.0f;
	const float Top = WindowHeight * .5f - 18.0f;
	const FVector FramePoint(0.0f, FMath::Clamp(Eyes.Y, -Side, Side), FMath::Clamp(Eyes.Z, -Top, Top));
	const FVector Target = DoorTransform.TransformPosition(FramePoint);
	const FVector TowardDoor = (Target - Position).GetSafeNormal2D();
	const float FacingDot = FVector::DotProduct(Interactor->GetActorForwardVector().GetSafeNormal2D(), TowardDoor);
	const bool bWithinOpening = FMath::Abs(Local.Y) <= WindowWidth * .5f - 5.0f && FMath::Abs(Local.Z) <= WindowHeight * .5f;
	const float DoorwayDepth = FMath::Abs(Local.X);
	const bool bNearEitherSide = bWithinOpening && DoorwayDepth <= (IsOpen() ? CloseWithoutFacingReach : OpenWithoutFacingReach);
	if (!bNearEitherSide && FacingDot < MinimumFacingDot) return false;
	// 문턱 바로 근처에서 나온 직후에는 닫기를 우선한다. 그 밖에서는 문을 향해야 아이템보다 우선한다.
	const bool bDoorHasPriority = (IsOpen() && bWithinOpening && DoorwayDepth <= ClosePriorityReach) || FacingDot >= FacingDoorForPickupPriority;
	return MeetsInteractionRequirements(Interactor, !bDoorHasPriority) && CanSeeInteractionPoint(Interactor, Target);
}

bool AYKSwingDoor::RequestToggle(APawn* Interactor)
{
	if (!HasAuthority() || !CanInteract(Interactor)) return false;
	if (IsOpen() && (IsAnimating() || IsPassageOccupied()))
	{
		// 열리는 중이거나 통로를 사용 중이면 닫기 요청을 짧게 보관한다.
		PendingCloseUntil = GetWorld()->GetTimeSeconds() + CloseRequestLifetime;
		return true;
	}
	return SetWindowOpen(!IsOpen());
}

void AYKSwingDoor::UpdateDoorAccess()
{
	if (PendingCloseUntil >= 0.0)
	{
		if (GetWorld()->GetTimeSeconds() > PendingCloseUntil)
		{
			PendingCloseUntil = -1.0;
		}
		else if (IsOpen() && !IsAnimating() && !IsPoliceInApproach())
		{
			SetWindowOpen(false); // The shared blocker guard keeps the door open while any pawn occupies the passage.
		}
	}
	CheckPoliceApproach();
}

bool AYKSwingDoor::IsPoliceInApproach() const
{
	// Use an explicit query so the door can detect police capsules without changing collision or overlap settings on AI.
	const FVector Extent(PoliceApproachDistance, WindowWidth * .5f + 18.0f, WindowHeight * .5f + 20.0f);
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent * GetActorScale3D().GetAbs());
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(YKDoorPoliceApproach), false, this);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), GetActorQuat(), Objects, Shape, QueryParams);
	return Overlaps.ContainsByPredicate([](const FOverlapResult& Result)
	{
		return IsValid(Cast<AYKAIPoliceCharacter>(Result.GetActor()));
	});
}

float AYKSwingDoor::HingeSide(int32 LeafIndex) const
{
	return (bDoubleLeaf ? LeafIndex == 1 : bHingeOnPositiveY) ? 1.0f : -1.0f;
}

float AYKSwingDoor::GetClearOpeningHeight() const
{
	return WindowHeight;
}

void AYKSwingDoor::ConfigureGeometry()
{
	const float Width = FMath::Max(100.0f, WindowWidth);
	const float Height = FMath::Max(180.0f, WindowHeight);
	const float LeafWidth = Width / (bDoubleLeaf ? 2.0f : 1.0f) - 2.0f;
	const float PanelHeight = Height - 4.0f;
	const float FaceDepth = 8.0f;
	const float StileWidth = 10.0f;
	const float HandleY = LeafWidth - 20.0f;
	const float HandleZ = -PanelHeight * .5f + 103.0f;
	UMaterialInterface* Panel = PanelMaterial ? PanelMaterial.Get() : FrameMaterial.Get();
	UMaterialInterface* Inset = InsetMaterial ? InsetMaterial.Get() : Panel;
	UMaterialInterface* Hardware = HardwareMaterial ? HardwareMaterial.Get() : FrameMaterial.Get();
	PassageBlocker->SetBoxExtent(FVector(FrameDepth * .5f, Width * .5f, Height * .5f));
	for (int32 Leaf = 0; Leaf < DoorPivots.Num(); ++Leaf)
	{
		const float Side = HingeSide(Leaf);
		const bool bActive = Leaf == 0 || bDoubleLeaf;
		DoorPivots[Leaf]->SetRelativeLocation(FVector(0.0f, Side * (Width * .5f - 1.0f), 0.0f));
		DoorPivots[Leaf]->SetVisibility(bActive, true);
		if (!bActive)
		{
			continue;
		}
		auto SetPart = [&](int32 Index, float X, float Y, float Z, const FVector& Size, UMaterialInterface* Material, bool bHinge = false)
		{
			UStaticMeshComponent* Part = DoorParts[Leaf * PartsPerLeaf + Index];
			Part->SetStaticMesh(bHinge ? HingeMesh.Get() : FrameMesh.Get());
			Part->SetRelativeLocation(FVector(X, -Side * Y, Z));
			Part->SetRelativeScale3D(Size / 100.0f);
			Part->SetMaterial(0, Material);
		};
		SetPart(0, 0, LeafWidth * .5f, 0, FVector(6, LeafWidth, PanelHeight), Panel);
		SetPart(1, 0, StileWidth * .5f, 0, FVector(FaceDepth, StileWidth, PanelHeight), FrameMaterial);
		SetPart(2, 0, LeafWidth - StileWidth * .5f, 0, FVector(FaceDepth, StileWidth, PanelHeight), FrameMaterial);
		SetPart(3, 0, LeafWidth * .5f, PanelHeight * .5f - 6, FVector(FaceDepth, LeafWidth - 2 * StileWidth, 12), FrameMaterial);
		SetPart(4, 0, LeafWidth * .5f, HandleZ, FVector(FaceDepth, LeafWidth - 2 * StileWidth, 12), FrameMaterial);
		SetPart(5, 0, LeafWidth * .5f, -PanelHeight * .5f + 8, FVector(FaceDepth, LeafWidth - 2 * StileWidth, 16), FrameMaterial);
		const float Top = PanelHeight * .5f - 18;
		const float Bottom = -PanelHeight * .5f + 22;
		SetPart(6, 0, LeafWidth * .5f, (Top + HandleZ) * .5f + 5, FVector(7, LeafWidth - 28, Top - HandleZ - 10), Inset);
		SetPart(7, 0, LeafWidth * .5f, (Bottom + HandleZ) * .5f - 5, FVector(7, LeafWidth - 28, HandleZ - Bottom - 10), Inset);
		SetPart(8, 7, HandleY, HandleZ, FVector(9, 5, 21), Hardware);
		SetPart(9, -7, HandleY, HandleZ, FVector(9, 5, 21), Hardware);
		SetPart(10, 4, 1, PanelHeight * .31f, FVector(8, 8, 20), Hardware, true);
		SetPart(11, 4, 1, -PanelHeight * .31f, FVector(8, 8, 20), Hardware, true);
	}
}

void AYKSwingDoor::ApplyOpeningPose(float Alpha)
{
	const float Angle = FMath::Clamp(OpenAngle, 45.0f, 89.0f) * Alpha;
	for (int32 Leaf = 0; Leaf < DoorPivots.Num(); ++Leaf)
	{
		DoorPivots[Leaf]->SetRelativeRotation(FRotator(0, HingeSide(Leaf) * Angle, 0));
	}
}

void AYKSwingDoor::SetLocalFocusHighlight(bool bFocused)
{
	for (int32 Leaf = 0; Leaf < (bDoubleLeaf ? 2 : 1); ++Leaf)
	{
		UStaticMeshComponent* Slab = DoorParts[Leaf * PartsPerLeaf];
		Slab->SetCustomDepthStencilValue(1);
		Slab->SetRenderCustomDepth(bFocused);
	}
}
