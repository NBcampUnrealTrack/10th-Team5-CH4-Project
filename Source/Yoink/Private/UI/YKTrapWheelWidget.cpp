#include "UI/YKTrapWheelWidget.h"
#include "Components/YKTrapSkillComponent.h"
#include "Components/CanvasPanel.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/DrawElements.h"
#include "GameFramework/GameStateBase.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
    // 실행 중 배경만 조절함. 0은 완전 투명, 1은 불투명.
    TAutoConsoleVariable<float> CVarTrapWheelOpacity(
        TEXT("yk.TrapWheel.Opacity"), 0.8f,
        TEXT("Trap wheel background opacity (0..1). Default: 0.8."), ECVF_Default);
}

// 에셋 없이도 같은 모양을 그리며, 지정된 데이터테이블 아이콘은 우선 사용함.
UYKTrapWheelWidget::UYKTrapWheelWidget(const FObjectInitializer& Initializer) : Super(Initializer)
{
}

void UYKTrapWheelWidget::Open(UYKTrapSkillComponent* Source)
{
    Skills = Source;
    Direction = FVector2D::ZeroVector;
    Selected = INDEX_NONE;
    bNoticeOnly = false;
    Icons.Reset();
    if (WheelCanvas) WheelCanvas->ClearChildren();
    if (!Source) return;
    for (int32 Index = 0; Index < Source->GetStates().Num(); ++Index)
    {
        const auto* Row = Source->GetRow(Index);
        Icons.Add(Row && !Row->Icon.IsNull() ? Row->Icon.LoadSynchronous() : nullptr);
    }
}

void UYKTrapWheelWidget::ShowNotice(const FText& Text, float Seconds)
{
    bNoticeOnly = true;
    NoticeText = Text;
    NoticeRemaining = FMath::Max(0.1f, Seconds);
}

void UYKTrapWheelWidget::AddDirection(FVector2D Delta)
{
    Direction = (Direction + Delta * CursorSpeed).GetClampedToMaxSize(2000);
    Selected = INDEX_NONE;
    if (!Skills.IsValid() || Skills->GetStates().IsEmpty() || Direction.SizeSquared() < 16 * 16) return;
    const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y));
    Selected = FMath::FloorToInt((Angle + 360.) * Skills->GetStates().Num() / 360. + 0.5) % Skills->GetStates().Num();
}

int32 UYKTrapWheelWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
    if (bNoticeOnly)
    {
        //스태미나 링과 같은 톤(반투명 검정, 연한 초록 띠, 둥근 모서리)으로 화면 가운데 아래에 그림. 끝 0.3초 동안 흐려짐
        const float Alpha = FMath::Clamp(NoticeRemaining / 0.3f, 0.f, 1.f);
        const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 20);
        const FVector2D TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(NoticeText, Font);
        const FVector2D Size = AllottedGeometry.GetLocalSize();
        //화면 가운데보다 조금 아래, 가로 가운데 정렬
        const FVector2D NoticePadding(18, 9);
        const FVector2D BoxSize = TextSize + NoticePadding * 2 + FVector2D(8, 0);
        //아이템 이름 표시 바로 아래 줄에 오도록 둠
        const FVector2D BoxPos(Size.X * 0.5 - BoxSize.X * 0.5, Size.Y * 0.67);
        //스태미나 링 바탕과 같은 반투명 검정, 왼쪽에 스태미나 링과 같은 연한 초록 띠
        static const FSlateRoundedBoxBrush Background(FLinearColor::White, 10.f);
        FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(BoxPos)),
            &Background, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f * Alpha));
        FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2D(4, BoxSize.Y - 14), FSlateLayoutTransform(BoxPos + FVector2D(9, 7))),
            &Background, ESlateDrawEffect::None, FLinearColor(0.75f, 0.95f, 0.75f, Alpha));
        FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(BoxPos + NoticePadding + FVector2D(8, 0))),
            NoticeText, Font, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Alpha));
        return Layer + 2;
    }
    if (!Skills.IsValid() || Skills->GetStates().IsEmpty()) return Layer;
    const auto* GS = GetWorld()->GetGameState();
    if (!GS) return Layer;
    const auto& States = Skills->GetStates();
    const int32 Count = States.Num();
    const FVector2f Center(AllottedGeometry.GetLocalSize() * 0.5f);
    // 작은 창에서도 원형과 글자의 비율을 함께 유지함. 중앙 구멍은 지름의 40%.
    const FVector2D ViewSize = AllottedGeometry.GetLocalSize();
    const float Scale = FMath::Min(1.f, static_cast<float>(FMath::Min(ViewSize.X, ViewSize.Y)) / 500.f);
    const float Outer = 205.f * Scale;
    const float Inner = Outer * 0.40f;
    const FLinearColor Navy = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("202738")));
    const FLinearColor Cream = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("F7EDE0")));
    const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("FF8B2C")));
    const FLinearColor Disabled = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("A6A3A0")));
    const FLinearColor Cooldown = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("929CAC")));
    auto Point = [&](float Angle, float Radius)
    {
        const float Radians = FMath::DegreesToRadians(Angle);
        return Center + FVector2f(FMath::Sin(Radians), -FMath::Cos(Radians)) * Radius;
    };
    auto Line = [&](const TArray<FVector2f>& Points, int32 Z, float Width = 2.f)
    {
        FSlateDrawElement::MakeLines(OutDrawElements, Z, AllottedGeometry.ToPaintGeometry(),
            Points, ESlateDrawEffect::None, Navy, true, Width * Scale);
    };
    // 같은 각도 범위를 삼각형으로 채우고 경계선에 안티앨리어싱을 적용함.
    auto Sector = [&](float Start, float End, FLinearColor Color, int32 Z)
    {
        if (End <= Start) return;
        TArray<FSlateVertex> Vertices;
        TArray<SlateIndex> Indices;
        const int32 Steps = FMath::Max(1, FMath::CeilToInt((End - Start) / 2.f));
        Color.A *= FMath::Clamp(CVarTrapWheelOpacity.GetValueOnGameThread(), 0.f, 1.f);
        const FColor Tint = (Color * InWidgetStyle.GetColorAndOpacityTint()).ToFColor(true);
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            const float Angle = FMath::Lerp(Start, End, static_cast<float>(Step) / Steps);
            for (float Radius : {Inner, Outer})
            {
                Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                    AllottedGeometry.GetAccumulatedRenderTransform(), Point(Angle, Radius), FVector2f::ZeroVector, Tint));
            }
            if (Step < Steps)
            {
                const SlateIndex V = static_cast<SlateIndex>(Step * 2);
                Indices.Append({V, static_cast<SlateIndex>(V + 1), static_cast<SlateIndex>(V + 2),
                    static_cast<SlateIndex>(V + 1), static_cast<SlateIndex>(V + 3), static_cast<SlateIndex>(V + 2)});
            }
        }
        FSlateDrawElement::MakeCustomVerts(OutDrawElements, Z, FSlateResourceHandle(), Vertices, Indices, nullptr, 0, 0);
    };
    auto Text = [&](const FText& Value, FVector2f Position, int32 Size, bool Bold)
    {
        FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Bold ? "Bold" : "Regular", FMath::Max(9, FMath::RoundToInt(Size * Scale)));
        const FVector2D Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font);
        FSlateDrawElement::MakeText(OutDrawElements, Layer + 4,
            AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2D(Position) - Extent * 0.5)),
            Value, Font, ESlateDrawEffect::None, Navy);
    };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const auto* Row = Skills->GetRow(Index);
        const auto& State = States[Index];
        const float Angle = 360.f * Index / Count;
        const float Start = Angle - 180.f / Count;
        const float End = Angle + 180.f / Count;
        const bool NotReady = !Row || Row->PlaceClass.IsNull();
        const double Remaining = FMath::Max(0., State.NextChargeServerTime - GS->GetServerWorldTimeSeconds());
        const bool Recharging = !NotReady && State.Charges <= 0 && Row->RechargeSeconds > 0 && Remaining > 0.;
        const bool Empty = !NotReady && State.Charges <= 0 && !Recharging;
        Sector(Start, End, NotReady || Empty ? Disabled : (Index == Selected ? Orange : Cream), Layer);
        if (Recharging)
        {
            // 서버 충전 종료 시각으로만 계산함. 위쪽부터 시계 방향으로 덮개가 걷힘.
            const float Fraction = FMath::Clamp(static_cast<float>(Remaining / Row->RechargeSeconds), 0.f, 1.f);
            Sector(FMath::Lerp(End, Start, Fraction), End, Cooldown, Layer + 1);
        }
        TArray<FVector2f> Outline;
        for (int32 Step = 0; Step <= 60; ++Step) Outline.Add(Point(FMath::Lerp(Start, End, Step / 60.f), Outer));
        for (int32 Step = 60; Step >= 0; --Step) Outline.Add(Point(FMath::Lerp(Start, End, Step / 60.f), Inner));
        const FVector2f FirstOutlinePoint = Outline[0];
        Outline.Add(FirstOutlinePoint);
        Line(Outline, Layer + 2);

        const FVector2f Content = Point(Angle, Outer * 0.65f);
        const FVector2f IconCenter = Content - FVector2f(0, 24.f * Scale);
        if (Icons.IsValidIndex(Index) && Icons[Index])
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Icons[Index]);
            Brush.ImageSize = FVector2D(48, 48);
            const FVector2D Extent(48.f * Scale, 48.f * Scale);
            FSlateDrawElement::MakeBox(OutDrawElements, Layer + 3,
                AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2D(IconCenter) - Extent * 0.5)),
                &Brush, ESlateDrawEffect::None, NotReady ? FLinearColor(0.6f, 0.6f, 0.6f) : FLinearColor::White);
        }
        else
        {
            // 기본 슬롯의 아이콘도 코드로 제공하므로 별도 텍스처 임포트가 필요 없음.
            auto IconLine = [&](TArray<FVector2f> Points)
            {
                for (auto& P : Points) P = IconCenter + P * Scale;
                Line(Points, Layer + 3, 2.5f);
            };
            const FString Name = Row ? Row->DisplayName.ToString() : FString();
            const FString ClassPath = Row ? Row->PlaceClass.ToString() : FString();
            if (Name.Contains(TEXT("미믹")) || ClassPath.Contains(TEXT("Mimic")))
            {
                IconLine({{-25, 17}, {-25, -10}, {-20, -20}, {20, -20}, {25, -10}, {25, 17}, {-25, 17}});
                IconLine({{-25, -3}, {25, -3}});
                IconLine({{-17, -3}, {-11, 5}, {-5, -3}, {1, 5}, {7, -3}, {13, 5}, {19, -3}});
                IconLine({{-10, -20}, {-10, -10}});
                IconLine({{10, -20}, {10, -10}});
            }
            else if (Name.Contains(TEXT("끈끈")) || ClassPath.Contains(TEXT("Sticky")))
            {
                TArray<FVector2f> Puddle;
                for (int32 Step = 0; Step <= 64; ++Step)
                {
                    const float A = 2.f * PI * Step / 64.f;
                    const float R = 1.f + 0.16f * FMath::Sin(5.f * A);
                    Puddle.Add(FVector2f(25.f * FMath::Cos(A) * R, 13.f * FMath::Sin(A) * R));
                }
                IconLine(Puddle);
            }
            else
            {
                IconLine({{-27, 0}, {-24, -13}, {-16, -6}, {-8, -17}, {0, -8}, {8, -17}, {16, -6}, {24, -13}, {27, 0}, {21, 12}, {0, 18}, {-21, 12}, {-27, 0}});
                IconLine({{-23, 3}, {-15, 7}, {-7, 3}, {0, 8}, {7, 3}, {15, 7}, {23, 3}});
            }
        }
        Text(Row ? Row->DisplayName : NSLOCTEXT("TrapWheel", "MissingRow", "미지정"), Content + FVector2f(0, 17 * Scale), 18, true);
        FText Detail;
        if (NotReady) Detail = NSLOCTEXT("TrapWheel", "Preparing", "준비 중");
        else if (Recharging)
        {
            FNumberFormattingOptions Format;
            Format.MinimumFractionalDigits = 1;
            Format.MaximumFractionalDigits = 1;
            Detail = FText::Format(NSLOCTEXT("TrapWheel", "SecondsLeft", "{0}초"), FText::AsNumber(Remaining, &Format));
        }
        else Detail = FText::Format(NSLOCTEXT("TrapWheel", "Charges", "{0}/{1}"), FText::AsNumber(State.Charges), FText::AsNumber(Row->MaxCharges));
        Text(Detail, Content + FVector2f(0, 43 * Scale), 16, false);
    }
    return Layer + 4;
}

void UYKTrapWheelWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (bNoticeOnly)
    {
        NoticeRemaining -= DeltaSeconds;
        if (NoticeRemaining <= 0.f)
        {
            RemoveFromParent();
        }
        return;
    }
    // 쿨타임은 NativePaint에서 서버 시각으로 갱신하므로 프레임마다 다시 그림.
    InvalidateLayoutAndVolatility();
}
