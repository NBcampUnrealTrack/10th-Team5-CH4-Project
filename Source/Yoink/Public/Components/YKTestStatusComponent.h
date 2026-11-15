#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YKTestStatusComponent.generated.h"

class AHUD;
class UCanvas;
class UYKCarryComponent;
class UYKStaminaComponent;
struct FCanvasUVTri;

//속도 게이지를 캐릭터 주변 어디에 그릴지 고름. 기본값은 첫 항목임
UENUM()
enum class EYKTestSpeedGaugeStyle : uint8
{
	SideBar UMETA(DisplayName = "A. Side Bar"),
	FootArc UMETA(DisplayName = "B. Foot Arc")
};

//개발 중 스태미나·이동 속도·운반 상태를 캐릭터 주변에 그림. 시연 전 이 파일 2개와 캐릭터의 [테스트 UI] 표시 부분만 지우면 제거됨
UCLASS(ClassGroup = (Custom))
class YOINK_API UYKTestStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYKTestStatusComponent();

	//줍기 진행률 등 다른 테스트 표시에서도 쓰도록 원형 진행 바 그리기를 공개함. Ratio는 12시 방향부터 시계 방향으로 채움
	static void DrawRingProgress(UCanvas* Canvas, const FVector2D& Center, float Radius, float Thickness, float Ratio,
		const FLinearColor& Color, const FLinearColor& BackgroundColor);

	//캐릭터가 생성 직후 BP 설정값을 넘겨줌
	EYKTestSpeedGaugeStyle SpeedGaugeStyle = EYKTestSpeedGaugeStyle::FootArc;
	bool bShowStaminaRing = true;
	bool bShowSpeedGauge = true;
	bool bShowCarryName = true;
	bool bShowPickupRing = true;

	//길게 누르기로 확정된 뒤 진행 링이 흐린 색에서 진해지는 데 걸리는 시간이며 단위는 초임
	float PressRingBlendSeconds = 0.1f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	//게이지 한 단계의 채움 정도와 최고 속도 표시선 위치. 표시선이 없으면 MarkerRatio는 음수임
	struct FSpeedGaugeValues
	{
		float FirstRatio = 0.0f;
		float SecondRatio = 0.0f;
		float MarkerRatio = -1.0f;
		bool bMarkerOnSecond = false;
	};

	void DrawStatus(AHUD* HUD, UCanvas* Canvas);
	FSpeedGaugeValues GetSpeedGaugeValues(float& OutSpeed) const;
	void DrawGaugeSideBar(UCanvas* Canvas, const FVector2D& BottomCenter, const FSpeedGaugeValues& Values, float Alpha) const;
	void DrawGaugeFootArc(UCanvas* Canvas, const FVector2D& Center, const FSpeedGaugeValues& Values, float Alpha) const;
	void DrawCarryName(UCanvas* Canvas) const;

	//키를 누른 순간부터 줍기·먹기 진행 링을 그림. 서버 진행이 오기 전에는 누른 시간으로 미리 계산함
	void DrawPressRing(UCanvas* Canvas, const FVector2D& Center) const;

	//중심 기준 원호를 사다리꼴 조각으로 나눠 삼각형으로 담음. 각도는 화면 기준 라디안이며 YScale로 납작하게 만듦
	static void AddArcTriangles(TArray<FCanvasUVTri>& Triangles, const FVector2D& Center, float Radius, float Thickness,
		float StartAngle, float SweepAngle, float YScale, const FLinearColor& Color, bool bRoundCaps);
	static void DrawTriangles(UCanvas* Canvas, const TArray<FCanvasUVTri>& Triangles);

	UPROPERTY(Transient)
	TObjectPtr<UYKStaminaComponent> StaminaComponent;

	UPROPERTY(Transient)
	TObjectPtr<UYKCarryComponent> CarryComponent;

	FDelegateHandle DrawHandle;

	//가득 찬 뒤, 멈춘 뒤 지난 시간. 시작할 때는 숨긴 상태로 두려고 충분히 큰 값으로 둠
	float StaminaFullElapsed = 100.0f;
	float GaugeIdleElapsed = 100.0f;
};
