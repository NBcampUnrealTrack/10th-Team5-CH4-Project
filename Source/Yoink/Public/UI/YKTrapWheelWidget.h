#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YKTrapWheelWidget.generated.h"

class UCanvasPanel;
class UTexture2D;
class UMaterialInterface;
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
    //원판 대신 화면 가운데 아래에 짧은 안내 문구만 띄우고, 시간이 지나면 스스로 사라짐
    void ShowNotice(const FText& Text, float Seconds);
protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    //도넛형 메뉴와 서버 쿨타임 덮개를 에셋 편집 없이 그림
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
    TArray<TObjectPtr<UTexture2D>> Icons;
    FVector2D Direction = FVector2D::ZeroVector;
    int32 Selected = INDEX_NONE;
    //안내 문구 모드일 때 띄울 글과 남은 시간
    FText NoticeText;
    float NoticeRemaining = 0.f;
    bool bNoticeOnly = false;
};
