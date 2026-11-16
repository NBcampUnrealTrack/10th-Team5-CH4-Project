#include "Components/YKTestStatusComponent.h"

#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/YKCarryComponent.h"
#include "Components/YKCharacterMovementComponent.h"
#include "Components/YKStaminaComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "Characters/YKPlayerController.h"

namespace
{
	//콘솔에서 yk.TestUI 0으로 숨기고 1로 다시 표시함
	TAutoConsoleVariable<int32> CVarYKTestUI(TEXT("yk.TestUI"), 1, TEXT("Show Yoink test status UI (stamina ring, speed gauge, carried item)."));

	constexpr float HoldSeconds = 0.3f;
	constexpr float FadeSeconds = 0.3f;
	//바깥 지름은 그대로 두고 안쪽으로 두껍게 함
	constexpr float StaminaRingRadius = 9.75f;
	constexpr float StaminaRingThickness = 6.0f;
	constexpr float MovingSpeedThreshold = 10.0f;
	constexpr int32 RingSegments = 48;

	const FLinearColor StaminaColor(0.75f, 0.95f, 0.75f);
	//남은 양이 FadeStart에서 FadeEnd로 줄어드는 동안 녹색에서 빨간 계열로 서서히 바꿈
	constexpr float LowStaminaFadeStart = 0.35f;
	constexpr float LowStaminaFadeEnd = 0.15f;
	const FLinearColor LowStaminaColor(1.0f, 0.55f, 0.5f);
	//고갈 뒤 달리기 키를 누르고 있을 때 반짝이는 두 색. 되돌리려면 빨간 계열 값으로 바꿈
	const FLinearColor HoldPulseDarkColor(0.4f, 0.12f, 0.12f, 0.85f);
	const FLinearColor HoldPulseLightColor(0.85f, 0.35f, 0.32f, 0.9f);

	//가장자리를 이 폭만큼 투명하게 번지게 해 계단 현상을 줄임. 단위는 px
	constexpr float EdgeFeather = 1.2f;
	constexpr int32 CapSegments = 8;
	const FLinearColor GaugeBackgroundColor(0.0f, 0.0f, 0.0f, 0.45f);
	//빈손 달리기까지는 연한 색, 버프로 넘어선 부분은 진한 색으로 다시 0부터 채움
	const FLinearColor SpeedFirstColor(0.55f, 0.78f, 1.0f);
	const FLinearColor SpeedSecondColor(0.12f, 0.35f, 0.85f);
	const FLinearColor MaxSpeedMarkerColor(1.0f, 0.85f, 0.2f);
	const FLinearColor PickupColor(1.0f, 0.88f, 0.55f);
	//먹는 중에는 줍기와 구분되게 연한 하늘색으로 그림
	const FLinearColor UseColor(0.6f, 0.85f, 1.0f);

	//누른 뒤 이 시간 전에는 진행 링을 그리지 않고, 길게 누르기로 확정되기 전에는 이 투명도로 흐리게 그림
	constexpr float PressRingHideSeconds = 0.1f;
	constexpr float PressRingUnconfirmedAlpha = 0.35f;

	//길게 누르기로 확정된 뒤 서버 진행이 도착하기를 기다리는 시간임. 이 시간이 지나도 진행이 없으면 줍는 중이 아니므로 그리지 않음
	constexpr float PressRingServerWaitSeconds = 0.25f;

	//상태가 끝난 뒤 잠시 유지했다가 흐려지는 투명도
	float GetFadeAlpha(float Elapsed)
	{
		return 1.0f - FMath::Clamp((Elapsed - HoldSeconds) / FadeSeconds, 0.0f, 1.0f);
	}

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A *= Alpha;
		return Color;
	}

	void DrawTile(UCanvas* Canvas, const FVector2D& Position, const FVector2D& Size, const FLinearColor& Color)
	{
		FCanvasTileItem Tile(Position, Size, Color);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}
}

UYKTestStatusComponent::UYKTestStatusComponent()
{
	//화면을 그릴 때만 계산하므로 Tick을 쓰지 않음
	PrimaryComponentTick.bCanEverTick = false;
}

void UYKTestStatusComponent::BeginPlay()
{
	Super::BeginPlay();

	StaminaComponent = GetOwner()->FindComponentByClass<UYKStaminaComponent>();
	CarryComponent = GetOwner()->FindComponentByClass<UYKCarryComponent>();
	DrawHandle = AHUD::OnHUDPostRender.AddUObject(this, &UYKTestStatusComponent::DrawStatus);
}

void UYKTestStatusComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AHUD::OnHUDPostRender.Remove(DrawHandle);
	Super::EndPlay(EndPlayReason);
}

void UYKTestStatusComponent::DrawStatus(AHUD* HUD, UCanvas* Canvas)
{
	//조작 중인 캐릭터의 화면에서만 그림
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!HUD || !Canvas || !Character || !Character->IsLocallyControlled() || HUD->GetOwningPlayerController() != Character->GetController()
		|| CVarYKTestUI.GetValueOnGameThread() == 0)
	{
		return;
	}

	//캡슐 위·아래 끝을 화면 좌표로 바꿔 머리와 발 위치로 씀
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Head = Canvas->Project(Character->GetActorLocation() + FVector::UpVector * HalfHeight);
	const FVector Feet = Canvas->Project(Character->GetActorLocation() - FVector::UpVector * HalfHeight);
	if (Head.Z <= 0.0f || Feet.Z <= 0.0f)
	{
		return;
	}

	const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
	float Speed = 0.0f;
	const FSpeedGaugeValues Values = GetSpeedGaugeValues(Speed);
	GaugeIdleElapsed = Speed > MovingSpeedThreshold ? 0.0f : GaugeIdleElapsed + DeltaSeconds;
	const float GaugeAlpha = GetFadeAlpha(GaugeIdleElapsed);

	//스태미나가 가득 찬 동안의 시간을 재서, 소모·회복이 끝나면 잠시 유지한 뒤 흐려지게 함
	float RingAlpha = 0.0f;
	float StaminaRatio = 1.0f;
	bool bExhausted = false;
	if (StaminaComponent)
	{
		const float Stamina = StaminaComponent->GetCurrentStamina();
		const float MaxStamina = StaminaComponent->GetMaxStamina();
		StaminaRatio = MaxStamina > 0.0f ? Stamina / MaxStamina : 0.0f;
		StaminaFullElapsed = StaminaRatio >= 1.0f ? StaminaFullElapsed + DeltaSeconds : 0.0f;
		RingAlpha = GetFadeAlpha(StaminaFullElapsed);
		bExhausted = Stamina <= 0.0f;
	}

	const FVector2D HeadPoint(Head.X, Head.Y);
	const FVector2D FeetPoint(Feet.X, Feet.Y);
	const float RingOuterRadius = StaminaRingRadius + StaminaRingThickness * 0.5f;
	//머리 오른쪽 위 모서리에 둠
	const FVector2D RingCenter = HeadPoint + FVector2D(43.0f, 20.0f);
	//이름이 링을 가리지 않게 이름을 먼저 그림
	if (bShowCarryName)
	{
		DrawCarryName(Canvas);
	}

	//줍기·먹기 진행 링은 스태미나 링 바로 아래에 그림
	if (bShowPickupRing)
	{
		DrawPressRing(Canvas, RingCenter + FVector2D(0.0f, RingOuterRadius * 2.0f + 4.0f));
	}

	if (bShowStaminaRing && RingAlpha > 0.0f)
	{
		//적게 남을수록 빨간 계열로 서서히 바뀜. 고갈 뒤에도 달리기 키를 누르고 있으면 빈 링을 어두운 빨강과 밝은 빨강 사이로 반짝여 키를 떼게 유도함
		FLinearColor Background = GaugeBackgroundColor;
		const UYKCharacterMovementComponent* YKMovement = Cast<UYKCharacterMovementComponent>(Character->GetCharacterMovement());
		if (bExhausted && YKMovement && YKMovement->IsHoldingSprintAfterExhaustion())
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.0f);
			Background = FMath::Lerp(HoldPulseDarkColor, HoldPulseLightColor, Pulse);
		}
		DrawRingProgress(Canvas, RingCenter, StaminaRingRadius, StaminaRingThickness, StaminaRatio,
			WithAlpha(FMath::Lerp(StaminaColor, LowStaminaColor, FMath::Clamp((LowStaminaFadeStart - StaminaRatio) / (LowStaminaFadeStart - LowStaminaFadeEnd), 0.0f, 1.0f)), RingAlpha), WithAlpha(Background, RingAlpha));
	}

	if (bShowSpeedGauge && GaugeAlpha > 0.0f)
	{
		if (SpeedGaugeStyle == EYKTestSpeedGaugeStyle::FootArc)
		{
			DrawGaugeFootArc(Canvas, FeetPoint, Values, GaugeAlpha);
		}
		else
		{
			//링 바로 오른쪽에 링 높이에 맞춰 세움
			DrawGaugeSideBar(Canvas, RingCenter + FVector2D(RingOuterRadius + 7.0f, 13.0f), Values, GaugeAlpha);
		}
	}

}

UYKTestStatusComponent::FSpeedGaugeValues UYKTestStatusComponent::GetSpeedGaugeValues(float& OutSpeed) const
{
	FSpeedGaugeValues Values;
	OutSpeed = 0.0f;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return Values;
	}

	//꼭대기는 빈손 달리기 최고 속도. 버프로 넘으면 두 번째 단계로 다시 0부터 채움
	const UYKCharacterMovementComponent* YKMovement = Cast<UYKCharacterMovementComponent>(Movement);
	const float TopSpeed = FMath::Max(Movement->MaxWalkSpeed * (YKMovement ? YKMovement->GetSprintSpeedMultiplier() : 1.0f), 1.0f);
	OutSpeed = Movement->Velocity.Size2D();
	const float SpeedRatio = OutSpeed / TopSpeed;
	Values.FirstRatio = FMath::Clamp(SpeedRatio, 0.0f, 1.0f);
	Values.SecondRatio = FMath::Clamp(SpeedRatio - 1.0f, 0.0f, 1.0f);

	//지금 낼 수 있는 최고 속도가 꼭대기와 다르면 그 높이에 선을 그림
	const float MaxRatio = Movement->GetMaxSpeed() / TopSpeed;
	if (FMath::Abs(MaxRatio - 1.0f) > 0.01f)
	{
		Values.bMarkerOnSecond = MaxRatio > 1.0f;
		Values.MarkerRatio = Values.bMarkerOnSecond ? FMath::Min(MaxRatio - 1.0f, 1.0f) : MaxRatio;
	}
	return Values;
}

void UYKTestStatusComponent::DrawGaugeSideBar(UCanvas* Canvas, const FVector2D& BottomCenter, const FSpeedGaugeValues& Values, float Alpha) const
{
	constexpr float Width = 6.0f;
	constexpr float Height = 26.0f;
	const float Left = BottomCenter.X - Width * 0.5f;
	const float Bottom = BottomCenter.Y;

	DrawTile(Canvas, FVector2D(Left, Bottom - Height), FVector2D(Width, Height), WithAlpha(GaugeBackgroundColor, Alpha));
	DrawTile(Canvas, FVector2D(Left, Bottom - Height * Values.FirstRatio), FVector2D(Width, Height * Values.FirstRatio), WithAlpha(SpeedFirstColor, Alpha));
	if (Values.SecondRatio > 0.0f)
	{
		DrawTile(Canvas, FVector2D(Left, Bottom - Height * Values.SecondRatio), FVector2D(Width, Height * Values.SecondRatio), WithAlpha(SpeedSecondColor, Alpha));
	}
	if (Values.MarkerRatio >= 0.0f)
	{
		DrawTile(Canvas, FVector2D(Left - 3.0f, Bottom - Height * Values.MarkerRatio - 1.0f), FVector2D(Width + 6.0f, 2.0f), WithAlpha(MaxSpeedMarkerColor, Alpha));
	}
}

void UYKTestStatusComponent::DrawGaugeFootArc(UCanvas* Canvas, const FVector2D& Center, const FSpeedGaugeValues& Values, float Alpha) const
{
	//발밑 앞쪽 반원을 왼쪽에서 오른쪽으로 채움. 바닥에 깔린 느낌이 나도록 세로로 납작하게 그림
	constexpr float Radius = 36.0f;
	constexpr float Thickness = 5.0f;
	constexpr float YScale = 0.45f;
	const auto GetAngle = [](float Ratio) { return PI - PI * Ratio; };

	TArray<FCanvasUVTri> Triangles;
	AddArcTriangles(Triangles, Center, Radius, Thickness, PI, -PI, YScale, WithAlpha(GaugeBackgroundColor, Alpha), true);
	if (Values.FirstRatio > 0.0f)
	{
		AddArcTriangles(Triangles, Center, Radius, Thickness, PI, -PI * Values.FirstRatio, YScale, WithAlpha(SpeedFirstColor, Alpha), true);
	}
	if (Values.SecondRatio > 0.0f)
	{
		AddArcTriangles(Triangles, Center, Radius, Thickness, PI, -PI * Values.SecondRatio, YScale, WithAlpha(SpeedSecondColor, Alpha), true);
	}
	if (Values.MarkerRatio >= 0.0f)
	{
		AddArcTriangles(Triangles, Center, Radius, Thickness + 6.0f, GetAngle(Values.MarkerRatio) + 0.025f, -0.05f, YScale,
			WithAlpha(MaxSpeedMarkerColor, Alpha), false);
	}
	DrawTriangles(Canvas, Triangles);
}

void UYKTestStatusComponent::DrawPressRing(UCanvas* Canvas, const FVector2D& Center) const
{
	if (!CarryComponent)
	{
		return;
	}

	//길게 누르기로 확정되기 전에는 흐리게 그리고, 확정된 뒤 짧은 시간 동안 점점 진해지게 함
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const AYKPlayerController* PlayerController = Character ? Cast<AYKPlayerController>(Character->GetController()) : nullptr;
	const float Held = PlayerController ? PlayerController->GetInteractHeldSeconds() : -1.0f;
	const float TapSeconds = PlayerController ? PlayerController->GetInteractTapSeconds() : 0.0f;
	const float Alpha = Held < 0.0f ? 1.0f
		: FMath::Lerp(PressRingUnconfirmedAlpha, 1.0f, FMath::Clamp((Held - TapSeconds) / FMath::Max(PressRingBlendSeconds, KINDA_SMALL_NUMBER), 0.0f, 1.0f));

	//서버의 진행이 오면 그 값을 그림. 시작 시각을 누른 순간으로 맞춰 두어 앞서 그린 링과 이어짐
	const float ServerProgress = CarryComponent->GetPickupProgress();
	if (ServerProgress >= 0.0f)
	{
		DrawRingProgress(Canvas, Center, StaminaRingRadius, StaminaRingThickness, ServerProgress,
			WithAlpha(CarryComponent->IsUsingItem() ? UseColor : PickupColor, Alpha), WithAlpha(GaugeBackgroundColor, Alpha));
		return;
	}

	//서버 진행이 오기 전에는 누른 시간으로 미리 그림. 짧게 누르기는 대부분 0.1초 안에 끝나 그리지 않음
	//키를 오래 누르고 있어도 실제로 줍는 중이 아니면 꽉 찬 링을 그리지 않음
	if (Held < PressRingHideSeconds || Held > TapSeconds + PressRingServerWaitSeconds)
	{
		return;
	}

	//서버와 같은 순서로 줍기를 먼저 보고, 주울 것이 없으면 먹기 시간을 씀
	AYKBaseItem* Candidate = CarryComponent->FindPickupCandidate();
	const bool bPickup = Candidate && CarryComponent->CanCarry(Candidate);
	const AYKBaseItem* Usable = bPickup ? nullptr : CarryComponent->FindUsableItem();
	const float Duration = bPickup ? CarryComponent->GetPickupSeconds(Candidate) : (Usable ? CarryComponent->GetUseSeconds() : 0.0f);
	if (Duration <= 0.0f)
	{
		return;
	}

	DrawRingProgress(Canvas, Center, StaminaRingRadius, StaminaRingThickness, Held / Duration,
		WithAlpha(bPickup ? PickupColor : UseColor, Alpha), WithAlpha(GaugeBackgroundColor, Alpha));
}

void UYKTestStatusComponent::DrawCarryName(UCanvas* Canvas) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !CarryComponent || !CarryComponent->IsCarrying())
	{
		return;
	}

	//BP_ 접두사와 _C 접미사를 떼서 짧게 보여줌
	const auto GetShortName = [](const AYKBaseItem* Item)
	{
		FString Name = Item->GetClass()->GetName();
		Name.RemoveFromStart(TEXT("BP_"));
		Name.RemoveFromEnd(TEXT("_C"));
		return Name;
	};
	const auto DrawName = [Canvas](const FVector2D& TopCenter, const FString& Name)
	{
		FCanvasTextItem Text(TopCenter, FText::FromString(Name), GEngine->GetSmallFont(), MaxSpeedMarkerColor);
		Text.bCentreX = true;
		Text.bOutlined = true;
		Canvas->DrawItem(Text);
	};

	//무기는 손에 들려 달릴 때 위치가 크게 흔들리므로 발밑 게이지 아래에 고정함
	const TArray<TObjectPtr<AYKBaseItem>>& Items = CarryComponent->GetCarriedItems();
	if (Items[0]->IsA<AYKBaseWeapon>())
	{
		const FVector Feet = Canvas->Project(Character->GetActorLocation() - FVector::UpVector * Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (Feet.Z > 0.0f)
		{
			DrawName(FVector2D(Feet.X, Feet.Y + 24.0f), GetShortName(Items[0]));
		}
		return;
	}

	//머리 소켓 바로 위부터 든 순서대로 위로 쌓음. 아래가 머리, 그 위가 왼쪽, 맨 위가 오른쪽 아이템임
	const FVector Head = Canvas->Project(Character->GetMesh()->GetSocketLocation(CarryComponent->GetCarrySocketName(Items[0])));
	if (Head.Z <= 0.0f)
	{
		return;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (IsValid(Items[Index]))
		{
			DrawName(FVector2D(Head.X, Head.Y - 22.0f - 14.0f * Index), GetShortName(Items[Index]));
		}
	}
}

void UYKTestStatusComponent::DrawRingProgress(UCanvas* Canvas, const FVector2D& Center, float Radius, float Thickness, float Ratio,
	const FLinearColor& Color, const FLinearColor& BackgroundColor)
{
	//배경은 한 바퀴, 진행분은 12시부터 시계 방향이며 끝을 둥글게 그림. 한 바퀴를 다 채우면 이음매가 겹치지 않게 둥근 끝을 뺌
	TArray<FCanvasUVTri> Triangles;
	AddArcTriangles(Triangles, Center, Radius, Thickness, -HALF_PI, 2.0f * PI, 1.0f, BackgroundColor, false);
	const float ClampedRatio = FMath::Clamp(Ratio, 0.0f, 1.0f);
	if (ClampedRatio > 0.0f)
	{
		AddArcTriangles(Triangles, Center, Radius, Thickness, -HALF_PI, 2.0f * PI * ClampedRatio, 1.0f, Color, ClampedRatio < 1.0f);
	}
	DrawTriangles(Canvas, Triangles);
}

void UYKTestStatusComponent::AddArcTriangles(TArray<FCanvasUVTri>& Triangles, const FVector2D& Center, float Radius, float Thickness,
	float StartAngle, float SweepAngle, float YScale, const FLinearColor& Color, bool bRoundCaps)
{
	const FLinearColor Clear = WithAlpha(Color, 0.0f);
	const auto AddTriangle = [&Triangles](const FVector2D& P0, const FVector2D& P1, const FVector2D& P2,
		const FLinearColor& C0, const FLinearColor& C1, const FLinearColor& C2)
	{
		FCanvasUVTri Triangle;
		Triangle.V0_Pos = P0;
		Triangle.V1_Pos = P1;
		Triangle.V2_Pos = P2;
		Triangle.V0_Color = C0;
		Triangle.V1_Color = C1;
		Triangle.V2_Color = C2;
		Triangles.Add(Triangle);
	};
	//첫 각도의 A·B 두 점과 다음 각도의 A·B 두 점으로 사다리꼴을 만듦. 색은 A쪽과 B쪽에 따로 줌
	const auto AddBand = [&AddTriangle](const FVector2D& A0, const FVector2D& B0, const FVector2D& A1, const FVector2D& B1,
		const FLinearColor& ColorA, const FLinearColor& ColorB)
	{
		AddTriangle(A0, B0, B1, ColorA, ColorB, ColorB);
		AddTriangle(A0, B1, A1, ColorA, ColorB, ColorA);
	};
	const auto GetDir = [YScale](float Angle) { return FVector2D(FMath::Cos(Angle), FMath::Sin(Angle) * YScale); };

	const int32 Steps = FMath::Max(1, FMath::CeilToInt(RingSegments * FMath::Abs(SweepAngle) / (2.0f * PI)));
	const float Inner = Radius - Thickness * 0.5f;
	const float Outer = Radius + Thickness * 0.5f;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const FVector2D Dir0 = GetDir(StartAngle + SweepAngle * Step / Steps);
		const FVector2D Dir1 = GetDir(StartAngle + SweepAngle * (Step + 1) / Steps);
		//안쪽 번짐, 본체, 바깥 번짐 순서로 세 겹을 그림
		AddBand(Center + Dir0 * (Inner - EdgeFeather), Center + Dir0 * Inner, Center + Dir1 * (Inner - EdgeFeather), Center + Dir1 * Inner, Clear, Color);
		AddBand(Center + Dir0 * Inner, Center + Dir0 * Outer, Center + Dir1 * Inner, Center + Dir1 * Outer, Color, Color);
		AddBand(Center + Dir0 * Outer, Center + Dir0 * (Outer + EdgeFeather), Center + Dir1 * Outer, Center + Dir1 * (Outer + EdgeFeather), Color, Clear);
	}

	if (!bRoundCaps)
	{
		return;
	}

	//시작과 끝에 진행 방향 바깥쪽으로 반원을 붙임
	const float HalfThickness = Thickness * 0.5f;
	const float Direction = SweepAngle >= 0.0f ? 1.0f : -1.0f;
	for (const float CapSign : {-1.0f, 1.0f})
	{
		const float Angle = CapSign < 0.0f ? StartAngle : StartAngle + SweepAngle;
		const FVector2D CapCenter = Center + GetDir(Angle) * Radius;
		const FVector2D Normal = GetDir(Angle).GetSafeNormal();
		const FVector2D Tangent = FVector2D(-FMath::Sin(Angle), FMath::Cos(Angle) * YScale).GetSafeNormal() * Direction * CapSign;
		for (int32 Step = 0; Step < CapSegments; ++Step)
		{
			const float Phi0 = PI * Step / CapSegments;
			const float Phi1 = PI * (Step + 1) / CapSegments;
			const FVector2D V0 = Normal * FMath::Cos(Phi0) + Tangent * FMath::Sin(Phi0);
			const FVector2D V1 = Normal * FMath::Cos(Phi1) + Tangent * FMath::Sin(Phi1);
			AddTriangle(CapCenter, CapCenter + V0 * HalfThickness, CapCenter + V1 * HalfThickness, Color, Color, Color);
			AddBand(CapCenter + V0 * HalfThickness, CapCenter + V0 * (HalfThickness + EdgeFeather),
				CapCenter + V1 * HalfThickness, CapCenter + V1 * (HalfThickness + EdgeFeather), Color, Clear);
		}
	}
}

void UYKTestStatusComponent::DrawTriangles(UCanvas* Canvas, const TArray<FCanvasUVTri>& Triangles)
{
	//GWhiteTexture는 RenderCore 모듈이 필요해서 캔버스 기본 흰 텍스처를 씀
	if (!Canvas || Triangles.IsEmpty() || !Canvas->DefaultTexture || !Canvas->DefaultTexture->GetResource())
	{
		return;
	}

	FCanvasTriangleItem Item(Triangles, Canvas->DefaultTexture->GetResource());
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}
