#include "Level/Windows/YKFoldingWindow.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKStatusEffectComponent.h"
#include "Core/Steal/YKStealGameState.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AYKFoldingWindow::AYKFoldingWindow()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetNetUpdateFrequency(10.0f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	WindowRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WindowRoot"));
	SetRootComponent(WindowRoot);
	UpperPivot = CreateDefaultSubobject<USceneComponent>(TEXT("UpperPivot"));
	UpperPivot->SetupAttachment(WindowRoot);
	LowerPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LowerPivot"));
	LowerPivot->SetupAttachment(UpperPivot);
	for (int32 I = 0; I < 4; ++I)
	{
		FixedFrame.Add(MakePart(*FString::Printf(TEXT("FixedFrame_%d"), I), WindowRoot));
		UpperFrame.Add(MakePart(*FString::Printf(TEXT("UpperLeafFrame_%d"), I), UpperPivot));
		LowerFrame.Add(MakePart(*FString::Printf(TEXT("LowerLeafFrame_%d"), I), LowerPivot));
	}
	UpperGlass = MakePart(TEXT("UpperGlass"), UpperPivot);
	LowerGlass = MakePart(TEXT("LowerGlass"), LowerPivot);
	for (int32 I = 0; I < 3; ++I)
	{
		UpperHinges.Add(MakePart(*FString::Printf(TEXT("TopHinge_%d"), I), WindowRoot));
		MiddleHinges.Add(MakePart(*FString::Printf(TEXT("MiddleHinge_%d"), I), UpperPivot));
	}
	Rollers.Add(MakePart(TEXT("LeftSliderRoller"), WindowRoot));
	Rollers.Add(MakePart(TEXT("RightSliderRoller"), WindowRoot));
	PassageBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("PassageBlocker"));
	PassageBlocker->SetupAttachment(WindowRoot);
	PassageBlocker->SetCollisionProfileName(TEXT("BlockAll"));
	// 닫힌 유리를 벽타기 발판으로 사용하지 않도록 이동 충돌은 유지하고 분류만 Dynamic으로 둔다.
	PassageBlocker->SetCollisionObjectType(ECC_WorldDynamic);
	PassageBlocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	PassageBlocker->SetGenerateOverlapEvents(false);
	PassageBlocker->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	FrameMesh = Cube.Object;
	HingeMesh = Cylinder.Object;
}

UStaticMeshComponent* AYKFoldingWindow::MakePart(FName Name, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	return Part;
}

void AYKFoldingWindow::SizePart(UStaticMeshComponent* Part, const FVector& Center, const FVector& Size, UMaterialInterface* Material, bool bSolid)
{
	Part->SetStaticMesh(FrameMesh);
	Part->SetRelativeLocation(Center);
	Part->SetRelativeScale3D(Size / 100.0);
	Part->SetMaterial(0, Material);
	Part->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Part->SetCanEverAffectNavigation(bSolid);
}

void AYKFoldingWindow::ConfigureGeometry()
{
	WindowWidth = FMath::Max(100.0f, WindowWidth);
	WindowHeight = FMath::Max(180.0f, WindowHeight);
	const float T = FMath::Clamp(FrameThickness, 4.0f, 16.0f);
	const float W = WindowWidth - 2.0f * T;
	const float H = WindowHeight - 2.0f * T;
	const float LeafHeight = H * 0.5f;
	const float Rail = 5.0f;
	const float LeafDepth = FMath::Min(FrameDepth * .7f, 10.0f);
	SizePart(FixedFrame[0], FVector(0, 0, (WindowHeight - T) * .5), FVector(FrameDepth, WindowWidth, T), FrameMaterial, true);
	SizePart(FixedFrame[1], FVector(0, 0, -(WindowHeight - T) * .5), FVector(FrameDepth, WindowWidth, T), FrameMaterial, true);
	for (int32 I = 0; I < 2; ++I)
	{
		const float Side = I == 0 ? -1.0f : 1.0f;
		SizePart(FixedFrame[I + 2], FVector(0, Side * (WindowWidth - T) * .5, 0), FVector(FrameDepth, T, H), FrameMaterial, true);
	}
	UpperPivot->SetRelativeLocation(FVector(0, 0, H * .5));
	LowerPivot->SetRelativeLocation(FVector(0, 0, -LeafHeight));
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Frame : {&UpperFrame, &LowerFrame})
	{
		SizePart((*Frame)[0], FVector(0, 0, -Rail * .5), FVector(LeafDepth, W, Rail), FrameMaterial, false);
		SizePart((*Frame)[1], FVector(0, 0, -LeafHeight + Rail * .5), FVector(LeafDepth, W, Rail), FrameMaterial, false);
		for (int32 I = 0; I < 2; ++I)
		{
			const float Side = I == 0 ? -1.0f : 1.0f;
			SizePart((*Frame)[I + 2], FVector(0, Side * (W - Rail) * .5, -LeafHeight * .5), FVector(LeafDepth, Rail, LeafHeight - 2 * Rail), FrameMaterial, false);
		}
	}
	SizePart(UpperGlass, FVector(0, 0, -LeafHeight * .5), FVector(1.2, W - 2 * Rail, LeafHeight - 2 * Rail), GlassMaterial, false);
	SizePart(LowerGlass, FVector(0, 0, -LeafHeight * .5), FVector(1.2, W - 2 * Rail, LeafHeight - 2 * Rail), GlassMaterial, false);
	for (int32 I = 0; I < 3; ++I)
	{
		for (UStaticMeshComponent* Part : {UpperHinges[I].Get(), MiddleHinges[I].Get()})
		{
			Part->SetStaticMesh(HingeMesh);
			Part->SetRelativeRotation(FRotator(0, 0, 90));
			Part->SetRelativeScale3D(FVector(.055, .055, .20));
			Part->SetMaterial(0, HardwareMaterial ? HardwareMaterial : FrameMaterial);
		}
		UpperHinges[I]->SetRelativeLocation(FVector(0, (I - 1) * W * .36, H * .5));
		MiddleHinges[I]->SetRelativeLocation(FVector(0, (I - 1) * W * .36, -LeafHeight));
	}
	for (UStaticMeshComponent* Part : Rollers)
	{
		Part->SetStaticMesh(HingeMesh);
		Part->SetRelativeRotation(FRotator(0, 0, 90));
		Part->SetRelativeScale3D(FVector(.06, .06, .10));
		Part->SetMaterial(0, HardwareMaterial ? HardwareMaterial : FrameMaterial);
	}
	PassageBlocker->SetBoxExtent(FVector(FrameDepth * .6, W * .5, H * .5));
}

void AYKFoldingWindow::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildWindow();
}

void AYKFoldingWindow::RebuildWindow()
{
	ConfigureGeometry();
	LastAppliedAlpha = -1;
	ApplyPose(HasActorBegunPlay() ? GetOpenAlpha() : (bInitiallyOpen ? 1.0f : 0.0f));
}

void AYKFoldingWindow::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		WindowState.bOpen = bInitiallyOpen;
		WindowState.FromAlpha = bInitiallyOpen ? 1.0f : 0.0f;
		WindowState.StartServerTime = ServerTime() - OpenDuration;
	}
	RebuildWindow();
	SetActorTickEnabled(IsAnimating());
}

float AYKFoldingWindow::ServerTime() const
{
	if (!GetWorld()) return 0;
	if (HasAuthority()) return GetWorld()->GetTimeSeconds();
	const AGameStateBase* GS = GetWorld()->GetGameState();
	return GS ? static_cast<float>(GS->GetServerWorldTimeSeconds()) : WindowState.StartServerTime;
}

float AYKFoldingWindow::GetOpenAlpha() const
{
	const float Target = WindowState.bOpen ? 1.0f : 0.0f;
	const float Time = FMath::Clamp((ServerTime() - WindowState.StartServerTime) / FMath::Max(.15f, OpenDuration), 0.0f, 1.0f);
	return FMath::Lerp(WindowState.FromAlpha, Target, FMath::SmoothStep(0.0f, 1.0f, Time));
}

bool AYKFoldingWindow::IsAnimating() const
{
	return !FMath::IsNearlyEqual(GetOpenAlpha(), WindowState.bOpen ? 1.0f : 0.0f, .0001f);
}

float AYKFoldingWindow::GetClearOpeningHeight() const
{
	// 유리 두께까지 고려한 보수적인 통과 높이. 기본 300cm 창문은 약 192cm를 확보한다.
	return FMath::Max(0.0f, (WindowHeight - 2 * FrameThickness) * (1 - FMath::Cos(FMath::DegreesToRadians(OpenAngle))) - FMath::Min(FrameDepth * .35f, 5.0f));
}

void AYKFoldingWindow::ApplyPose(float Alpha)
{
	if (FMath::IsNearlyEqual(LastAppliedAlpha, Alpha, .00001f)) return;
	LastAppliedAlpha = Alpha;
	ApplyOpeningPose(Alpha);
	// Keep the passage blocked until the opening motion is complete.
	PassageBlocker->SetCollisionEnabled(Alpha >= .999f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}

void AYKFoldingWindow::ApplyOpeningPose(float Alpha)
{
	const float Angle = FMath::Clamp(OpenAngle, 45.0f, 89.0f) * Alpha;
	UpperPivot->SetRelativeRotation(FRotator(Angle, 0, 0));
	// 아래 창짝은 위 창짝의 자식이다. 상대각을 -2배로 주면 최종 각도는 위 창짝과 반대가 된다.
	LowerPivot->SetRelativeRotation(FRotator(-2 * Angle, 0, 0));
	const float H = WindowHeight - 2 * FrameThickness;
	const float BottomZ = H * .5f - H * FMath::Cos(FMath::DegreesToRadians(Angle));
	for (int32 I = 0; I < Rollers.Num(); ++I)
	{
		Rollers[I]->SetRelativeLocation(FVector(-FrameDepth * .5f, (I == 0 ? -1 : 1) * (WindowWidth * .5f - FrameThickness), BottomZ));
	}
}

bool AYKFoldingWindow::IsPassageOccupied() const
{
	if (!GetWorld()) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKWindowSafety), false, this);
	const FVector Extent(30, WindowWidth * .5f - FrameThickness + 5, WindowHeight * .5f - FrameThickness + 5);
	const FVector Scale = GetActorScale3D().GetAbs();
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), GetActorQuat(), Objects, FCollisionShape::MakeBox(Extent * Scale), Params);
	for (const FOverlapResult& Result : Overlaps)
	{
		// 래그돌에서는 캡슐 대신 PhysicsBody 메시가 겹칠 수 있다. 사람만 검사해 소품은 제외한다.
		if (IsValid(Result.GetActor()) && Result.GetActor()->IsA<APawn>()) return true;
	}
	return false;
}

float AYKFoldingWindow::DistanceSquaredToOpening(const FVector& WorldPoint) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
	const FVector Closest(0, FMath::Clamp(Local.Y, -WindowWidth * .5, WindowWidth * .5), FMath::Clamp(Local.Z, -WindowHeight * .5, WindowHeight * .5));
	return FVector::DistSquared(WorldPoint, GetActorTransform().TransformPosition(Closest));
}

bool AYKFoldingWindow::MeetsInteractionRequirements(APawn* Interactor, bool bYieldToNearbyPickup) const
{
	if (!IsValid(Interactor) || !Interactor->GetController() || DistanceSquaredToOpening(Interactor->GetActorLocation()) > FMath::Square(InteractionDistance)) return false;
	if (const AYKStealGameState* GS = GetWorld()->GetGameState<AYKStealGameState>(); GS && GS->IsGameplayInputLocked()) return false;
	if (const UYKStatusEffectComponent* Status = Interactor->FindComponentByClass<UYKStatusEffectComponent>(); Status && Status->GetCurrentStatus() != EYKStatusEffect::None) return false;
	// 아이템을 줍거나 사용 중인 입력은 창문이 가로채지 않는다.
	if (const UYKCarryComponent* Carry = Interactor->FindComponentByClass<UYKCarryComponent>())
	{
		if (Carry->GetPickupProgress() >= 0.0f) return false;
		if (bYieldToNearbyPickup)
		{
			const AYKBaseItem* Item = Carry->FindPickupCandidate();
			if (Item && Carry->CanCarry(Item)) return false;
		}
	}
	return true;
}

bool AYKFoldingWindow::CanSeeInteractionPoint(APawn* Interactor, const FVector& Target) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKWindowInteract), false, Interactor);
	TArray<AActor*> Attached;
	Interactor->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Interactor->GetPawnViewLocation(), Target, ECC_Visibility, Params) || Hit.GetActor() == this;
}

bool AYKFoldingWindow::CanInteract(APawn* Interactor) const
{
	if (!MeetsInteractionRequirements(Interactor, true)) return false;
	const FVector FocusPoint = InteractionFocusPoint();
	const FVector Toward = (FocusPoint - Interactor->GetActorLocation()).GetSafeNormal2D();
	if (!Toward.IsNearlyZero() && FVector::DotProduct(Interactor->GetActorForwardVector().GetSafeNormal2D(), Toward) < MinimumFacingDot) return false;
	return CanSeeInteractionPoint(Interactor, FocusPoint);
}

bool AYKFoldingWindow::RequestToggle(APawn* Interactor)
{
	const bool bEligible = HasAuthority() && !IsAnimating() && CanInteract(Interactor);
	const bool bAccepted = bEligible && SetWindowOpen(!WindowState.bOpen);
	UE_LOG(LogTemp, Verbose, TEXT("[FoldingWindow] %s pawn=%s authority=%d animating=%d eligible=%d accepted=%d location=%s"),
		*GetName(), *GetNameSafe(Interactor), HasAuthority(), IsAnimating(), bEligible, bAccepted,
		IsValid(Interactor) ? *Interactor->GetActorLocation().ToString() : TEXT("none"));
	return bAccepted;
}

bool AYKFoldingWindow::SetWindowOpen(bool bOpen)
{
	if (!HasAuthority() || (!bOpen && IsPassageOccupied())) return false;
	if (WindowState.bOpen == bOpen && !IsAnimating()) return false;
	const float Alpha = GetOpenAlpha();
	WindowState.bOpen = bOpen;
	WindowState.FromAlpha = Alpha;
	WindowState.StartServerTime = ServerTime();
	++WindowState.Revision;
	ForceNetUpdate();
	OnRep_WindowState();
	return true;
}

void AYKFoldingWindow::OnRep_WindowState()
{
	SetActorTickEnabled(true);
	ApplyPose(GetOpenAlpha());
	// 초기 복제나 이미 끝난 움직임에는 소리를 재생하지 않는다.
	if (WindowMotionSound && HasActorBegunPlay() && WindowState.Revision > 0 && IsAnimating() && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WindowMotionSound, GetActorLocation(), 1.0f, 1.0f, 0.0f, WindowSoundAttenuation);
	}
	OnOpenStateChanged.Broadcast(WindowState.bOpen);
}

void AYKFoldingWindow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 닫히기 시작한 뒤 누군가 들어오더라도 끼이지 않도록 서버가 다시 열어 준다.
	if (HasAuthority() && !WindowState.bOpen && IsAnimating() && IsPassageOccupied()) SetWindowOpen(true);
	ApplyPose(GetOpenAlpha());
	if (!IsAnimating()) SetActorTickEnabled(false);
}

void AYKFoldingWindow::SetLocalFocusHighlight(bool bFocused)
{
	for (const auto* Parts : {&UpperFrame, &LowerFrame})
	{
		for (UStaticMeshComponent* Part : *Parts)
		{
			Part->SetCustomDepthStencilValue(1);
			Part->SetRenderCustomDepth(bFocused);
		}
	}
}

void AYKFoldingWindow::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYKFoldingWindow, WindowState);
}
