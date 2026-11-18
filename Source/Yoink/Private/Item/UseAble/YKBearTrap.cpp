#include "Item/UseAble/YKBearTrap.h"

#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	//턱이 다 닫힐 때까지 걸리는 시간과 닫힌 각도임. 각도는 메시가 받침에 닿는 값으로 맞춤
	constexpr float JawCloseSeconds = 0.12f;
	constexpr float JawClosedRoll = 95.0f;
}

AYKBearTrap::AYKBearTrap()
{
	TrapEffect = EYKTrapEffect::Rooted;

	//닫힐 때만 Tick을 켬
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	//받침 메시 기준 경첩 위치에 붙임. 받침 크기를 바꾸면 같이 따라감
	JawMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JawMesh"));
	JawMesh->SetupAttachment(TrapMesh);
	JawMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	JawMesh->SetRelativeLocation(FVector(0.0f, -12.3f, -30.7f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> JawAsset(TEXT("/Game/AYoink/Items/Trap/Mesh/SM_BearTrap_Jaw.SM_BearTrap_Jaw"));
	JawMesh->SetStaticMesh(JawAsset.Object);
}

void AYKBearTrap::PlaySprungVisual()
{
	CloseElapsed = 0.0f;
	SetActorTickEnabled(true);
}

void AYKBearTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CloseElapsed += DeltaSeconds;
	const float Alpha = FMath::Min(CloseElapsed / JawCloseSeconds, 1.0f);
	JawMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, JawClosedRoll * Alpha));
	if (Alpha >= 1.0f)
	{
		SetActorTickEnabled(false);
	}
}
