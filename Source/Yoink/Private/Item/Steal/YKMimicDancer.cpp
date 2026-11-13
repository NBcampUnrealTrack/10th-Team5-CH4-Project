#include "Item/Steal/YKMimicDancer.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"

AYKMimicDancer::AYKMimicDancer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	//춤추는 미믹은 보여 주기만 해서 아무것과도 부딪히지 않음
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Mesh;
}

void AYKMimicDancer::StartDance(AActor* Target)
{
	DanceTarget = Target;
	SetLifeSpan(DanceDuration);
}

void AYKMimicDancer::BeginPlay()
{
	Super::BeginPlay();

	//데디 서버는 화면이 없어서 애니메이션을 틀지 않음
	if (DanceAnimation && !IsNetMode(NM_DedicatedServer))
	{
		Mesh->PlayAnimation(DanceAnimation, true);
	}
}

void AYKMimicDancer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AYKMimicDancer, DanceTarget);
}

void AYKMimicDancer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AActor* Target = DanceTarget.Get();
	if (!Target)
	{
		return;
	}

	//대상 둘레를 돌면서 위아래로 튀고, 도는 방향을 바라봄
	DanceElapsed += DeltaTime;
	const float AngleRadians = FMath::DegreesToRadians(OrbitDegreesPerSecond * DanceElapsed);
	const FVector Offset(FMath::Cos(AngleRadians) * OrbitRadius, FMath::Sin(AngleRadians) * OrbitRadius, 0.0f);
	const float Hop = FMath::Abs(FMath::Sin(AngleRadians * 2.0f)) * HopHeight;
	const float FacingYaw = FMath::RadiansToDegrees(AngleRadians) + (OrbitDegreesPerSecond >= 0.0f ? 90.0f : -90.0f);

	//대상 캡슐 중심이 아니라 발 높이에 맞추려고 대상 바닥 기준으로 둠
	const FVector TargetFeet = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
	SetActorLocationAndRotation(TargetFeet + Offset + FVector(0.0f, 0.0f, Hop), FRotator(0.0f, FacingYaw, 0.0f));
}
