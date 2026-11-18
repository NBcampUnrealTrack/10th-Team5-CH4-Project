#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKTrapWheelWidget.generated.h"

class UCanvasPanel;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTextBlock;
class UYKTrapSkillComponent;

UCLASS()
class YOINK_API UYKTrapWheelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UYKTrapWheelWidget(const FObjectInitializer& Initializer);
    void Open(UYKTrapSkillComponent* Source);
    void AddDirection(FVector2D Delta);
    int32 GetSelection() const { return Selected; }
protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    //가운데 점에서 지금 고르는 방향까지 선을 그려 마우스 위치를 보여 줌
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<UCanvasPanel> WheelCanvas;
    UPROPERTY(EditDefaultsOnly, Category="Trap")
    TObjectPtr<UMaterialInterface> SegmentMaterial;
    //마우스 이동량에 곱하는 배율. 원판 안에서 점이 움직이는 속도. WBP_TrapWheel에서 빌드 없이 조정 가능
    UPROPERTY(EditAnywhere, Category="Trap", meta=(ClampMin="0.1"))
    float CursorSpeed = 1.f;
private:
    TWeakObjectPtr<UYKTrapSkillComponent> Skills;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Segments;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> Labels;
    FVector2D Direction = FVector2D::ZeroVector;
    int32 Selected = INDEX_NONE;
};
