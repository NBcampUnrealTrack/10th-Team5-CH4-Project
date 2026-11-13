#include "Components/YKMeleeHitBoxComponent.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

UYKMeleeHitBoxComponent::UYKMeleeHitBoxComponent()
{
	//박스 자체는 아무것도 막거나 겹치지 않고, 판정은 훑기 질의로만 함
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetGenerateOverlapEvents(false);

	//판정 중에만 돎. 애니메이션으로 손·무기 위치가 갱신된 뒤에 훑게 마지막 단계에서 돎
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UYKMeleeHitBoxComponent::BeginHitTrace()
{
	LastTraceLocation = GetComponentLocation();
	SetComponentTickEnabled(true);

	//이동 거리 0인 훑기도 그 자리에 겹친 대상을 돌려줌
	TraceFrom(LastTraceLocation);
}

void UYKMeleeHitBoxComponent::EndHitTrace()
{
	SetComponentTickEnabled(false);
}

bool UYKMeleeHitBoxComponent::IsHitTracing() const
{
	return IsComponentTickEnabled();
}

void UYKMeleeHitBoxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const FVector Start = LastTraceLocation;
	LastTraceLocation = GetComponentLocation();
	TraceFrom(Start);
}

void UYKMeleeHitBoxComponent::TraceFrom(const FVector& Start)
{
	const FVector End = GetComponentLocation();
	//프레임 사이 회전은 지금 회전으로 근사함
	const FQuat Rotation = GetComponentQuat();
	const FVector Extent = GetScaledBoxExtent();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(YKMeleeHit), false, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, Rotation, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Extent), Params);

#if ENABLE_DRAW_DEBUG
	//무기 판정 선과 같이 yk.Weapon.Debug 1일 때만 그림. 서버 월드에 그려서 리슨 서버 호스트 화면에서 보임
	static const IConsoleVariable* WeaponDebug = IConsoleManager::Get().FindConsoleVariable(TEXT("yk.Weapon.Debug"));
	if (WeaponDebug && WeaponDebug->GetInt() != 0)
	{
		const FColor Color = Hits.IsEmpty() ? FColor::Green : FColor::Red;
		DrawDebugBox(GetWorld(), End, Extent, Rotation, Color, false, 2.0f);
		DrawDebugLine(GetWorld(), Start, End, Color, false, 2.0f);
	}
#endif

	for (const FHitResult& Hit : Hits)
	{
		if (AActor* HitActor = Hit.GetActor())
		{
			OnMeleeHit.Broadcast(HitActor);
		}
	}
}
