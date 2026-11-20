#include "Item/YKItemSpawnLocationModifier.h"

#include "Components/BoxComponent.h"

AYKItemSpawnLocationModifier::AYKItemSpawnLocationModifier()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	//게임 중에는 판정만 하므로 상자를 숨김
	SetActorHiddenInGame(true);
}

bool AYKItemSpawnLocationModifier::PushOutside(FVector& InOutPoint) const
{
	const FTransform Transform = Area->GetComponentTransform();
	const FVector Extent = Area->GetUnscaledBoxExtent();
	FVector Local = Transform.InverseTransformPosition(InOutPoint);
	if (FMath::Abs(Local.X) > Extent.X || FMath::Abs(Local.Y) > Extent.Y || FMath::Abs(Local.Z) > Extent.Z)
	{
		return false;
	}

	//배율이 축마다 다를 수 있어서 실제 거리(cm)로 비교해 더 가까운 옆면으로 보냄. 옆면에서 30cm 더 밖에 둠
	const FVector Scale = Transform.GetScale3D().GetAbs();
	const float DistanceX = (Extent.X - FMath::Abs(Local.X)) * Scale.X;
	const float DistanceY = (Extent.Y - FMath::Abs(Local.Y)) * Scale.Y;
	if (DistanceX < DistanceY)
	{
		Local.X = (Local.X >= 0.0f ? 1.0f : -1.0f) * (Extent.X + 30.0f / Scale.X);
	}
	else
	{
		Local.Y = (Local.Y >= 0.0f ? 1.0f : -1.0f) * (Extent.Y + 30.0f / Scale.Y);
	}

	InOutPoint = Transform.TransformPosition(Local);
	return true;
}
