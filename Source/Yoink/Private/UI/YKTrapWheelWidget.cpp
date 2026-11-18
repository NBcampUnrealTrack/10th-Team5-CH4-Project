#include "UI/YKTrapWheelWidget.h"
#include "Components/YKTrapSkillComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UYKTrapWheelWidget::UYKTrapWheelWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Asset(TEXT("/Game/AYoink/Characters/Materials/M_TrapWheelSegment"));
    SegmentMaterial = Asset.Object;
}

void UYKTrapWheelWidget::Open(UYKTrapSkillComponent* Source)
{
    Skills = Source;
    if (!WheelCanvas || !Source || !SegmentMaterial) return;
    const int32 Count = Source->GetStates().Num();
    auto Place = [this](UWidget* Widget, FVector2D Offset, FVector2D Size, int32 Layer)
    {
        auto* Slot = WheelCanvas->AddChildToCanvas(Widget);
        Slot->SetAnchors(FAnchors(0.5f));
        Slot->SetAlignment(FVector2D(0.5,0.5));
        Slot->SetPosition(Offset);
        Slot->SetSize(Size);
        Slot->SetZOrder(Layer);
    };
    for (int32 i = 0; i < Count; ++i)
    {
        const float Angle = 360.f * i / Count;
        const auto* Row = Source->GetRow(i);
        auto* Segment = UMaterialInstanceDynamic::Create(SegmentMaterial, this);
        Segments.Add(Segment);
        Segment->SetScalarParameterValue(TEXT("StartAngle"), Angle - 180.f / Count);
        Segment->SetScalarParameterValue(TEXT("EndAngle"), Angle + 180.f / Count);
        auto* Image = WidgetTree->ConstructWidget<UImage>();
        Image->SetBrushFromMaterial(Segment);
        Place(Image, FVector2D::ZeroVector, FVector2D(320,320), 0);
        const double Radians = FMath::DegreesToRadians(Angle);
        const FVector2D Center(105 * FMath::Sin(Radians), -105 * FMath::Cos(Radians));
        if (Row && !Row->Icon.IsNull())
        {
            auto* Icon = WidgetTree->ConstructWidget<UImage>();
            Icon->SetBrushFromTexture(Row->Icon.LoadSynchronous());
            Place(Icon, Center - FVector2D(0,24), FVector2D(26,26), 1);
        }
        auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
        Label->SetJustification(ETextJustify::Center);
        auto Font = Label->GetFont();
        Font.Size = 13;
        Label->SetFont(Font);
        Place(Label, Center, FVector2D(130,50), 2);
        Labels.Add(Label);
    }
}

void UYKTrapWheelWidget::AddDirection(FVector2D Delta)
{
    Direction = (Direction + Delta * CursorSpeed).GetClampedToMaxSize(2000);
    Selected = INDEX_NONE;
    if (Segments.IsEmpty() || Direction.SizeSquared() < 16 * 16) return;
    const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y));
    Selected = FMath::FloorToInt((Angle + 360.) * Segments.Num() / 360. + 0.5) % Segments.Num();
}

int32 UYKTrapWheelWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
    const FVector2f Center = FVector2f(AllottedGeometry.GetLocalSize() * 0.5f);
    //누른 순간 마우스를 가운데 점으로 보고, 움직인 만큼 그대로 따라감
    const FVector2f Tip = Center + FVector2f(Direction);
    const FLinearColor Color(1.f, 1.f, 1.f, 0.9f);
    auto Dot = [&](const FVector2f& At, float Radius)
    {
        TArray<FVector2f> Points;
        for (int32 i = 0; i <= 12; ++i)
        {
            const float A = 2.f * PI * i / 12.f;
            Points.Add(At + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius);
        }
        FSlateDrawElement::MakeLines(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Radius * 2.f);
    };
    Dot(Center, 2.5f);
    if (Direction.SizeSquared() > 1.0)
    {
        FSlateDrawElement::MakeLines(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), TArray<FVector2f>{Center, Tip}, ESlateDrawEffect::None, Color, true, 2.f);
        Dot(Tip, 3.f);
    }
    return Layer;
}

void UYKTrapWheelWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const auto* GS = GetWorld()->GetGameState();
    if (!Skills.IsValid() || !GS) return;
    const auto& States = Skills->GetStates();
    for (int32 i = 0; i < Segments.Num() && i < States.Num(); ++i)
    {
        const auto* Row = Skills->GetRow(i);
        if (!Row) continue;
        const auto& State = States[i];
        const double Remaining = State.NextChargeServerTime - GS->GetServerWorldTimeSeconds();
        const float Fill = Row->RechargeSeconds > 0 ? FMath::Clamp(1. - Remaining / Row->RechargeSeconds, 0., 1.) : 1.;
        Segments[i]->SetScalarParameterValue(TEXT("Fill"), Fill);
        Segments[i]->SetScalarParameterValue(TEXT("bHighlighted"), i == Selected);
        Segments[i]->SetScalarParameterValue(TEXT("bDisabled"), State.Charges <= 0);
        const FText Text = FText::Format(NSLOCTEXT("TrapWheel","SlotLabel","{0} {1}/{2}"), Row->DisplayName, FText::AsNumber(State.Charges), FText::AsNumber(Row->MaxCharges));
        if (!Labels[i]->GetText().EqualTo(Text)) Labels[i]->SetText(Text);
    }
}
