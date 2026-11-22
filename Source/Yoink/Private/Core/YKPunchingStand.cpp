#include "Core/YKPunchingStand.h"
#include "Core/YKLobbyGameMode.h"
#include "Characters/YKPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/PlayerController.h"

AYKPunchingStand::AYKPunchingStand()
{
	//흔들리는 동안만 Tick을 켬
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultHitSound(TEXT("/Game/AYoink/Audio/SC_PunchHit.SC_PunchHit"));
	HitSound = DefaultHitSound.Object;
	//흔들림 멀티캐스트를 보내려면 복제가 켜져 있어야 함
	bReplicates = true;

	StandRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StandRoot"));
	SetRootComponent(StandRoot);

	StandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StandMesh"));
	WobblePivot = CreateDefaultSubobject<USceneComponent>(TEXT("WobblePivot"));
	WobblePivot->SetupAttachment(StandRoot);

	StandMesh->SetupAttachment(WobblePivot);

	PunchTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("PunchTarget"));
	PunchTarget->SetupAttachment(StandRoot);
	PunchTarget->SetBoxExtent(FVector(40.0f, 40.0f, 100.0f));
	PunchTarget->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	//타입 검색은 반응 설정과 상관없이 타입만 보고 찾음 (CollisionQueryFilterCallback.cpp 26~35). 그래서 반응을 다 꺼도 주먹에는 걸림
	PunchTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PunchTarget->SetCollisionObjectType(ECC_Pawn);
	PunchTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
	PunchTarget->SetGenerateOverlapEvents(false);
}

void AYKPunchingStand::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	//WobblePivot이 생기기 전에 맵에 놓은 샌드백은 메시가 StandRoot에 붙은 채로 저장돼 있음. 그대로면 WobblePivot을 돌려도 메시가 안 움직여서 다시 붙임
	if (StandMesh->GetAttachParent() != WobblePivot)
	{
		StandMesh->AttachToComponent(WobblePivot, FAttachmentTransformRules::KeepRelativeTransform);
	}

	//메시 바닥 가운데를 흔들림 중심으로 씀. 중심을 옮긴 만큼 메시를 반대로 옮겨서 화면 위치는 그대로
	const UStaticMesh* Mesh = StandMesh->GetStaticMesh();
	if (Mesh == nullptr) { return; }
	const FBox MeshBox = Mesh->GetBoundingBox();
	const FVector PivotLocation(MeshBox.GetCenter().X, MeshBox.GetCenter().Y, MeshBox.Min.Z);
	WobblePivot->SetRelativeLocation(PivotLocation);
	StandMesh->SetRelativeLocation(-PivotLocation);
	//판정 박스도 메시가 있는 곳으로. 박스 바닥이 메시 바닥에 닿게 둠
	PunchTarget->SetRelativeLocation(PivotLocation + FVector(0.0f, 0.0f, PunchTarget->GetUnscaledBoxExtent().Z));
}

void AYKPunchingStand::ReceivePunch(AYKPlayerCharacter* Puncher)
{
	if (!HasAuthority() || Puncher == nullptr) { return; }

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPunchTime < PunchCooldownSeconds) { return; }
	LastPunchTime = Now;

	MC_PlayWobble((GetActorLocation() - Puncher->GetActorLocation()).GetSafeNormal2D());

	if (TeamToJoin == EYKTeam::None) { return; }

	//팀 인원 확인과 변경은 모든 플레이어를 아는 로비 GameMode가 맡음. 경기 맵에 놓이면 GameMode가 달라서 팀은 안 바뀜
	AYKLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<AYKLobbyGameMode>();
	if (LobbyGameMode == nullptr) { return; }

	LobbyGameMode->ChangePlayerTeam(Puncher->GetController<APlayerController>(), TeamToJoin);
}

void AYKPunchingStand::MC_PlayWobble_Implementation(FVector_NetQuantizeNormal PunchDirection)
{
	//데디 서버는 화면이 없어서 흔들 필요 없음
	if (GetNetMode() == NM_DedicatedServer) { return; }

	//윗부분이 맞은 방향으로 먼저 넘어가게 하는 축. 위쪽 벡터를 이 축으로 돌리면 PunchDirection 쪽으로 기움
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FVector(PunchDirection));
	WobbleAxis = Axis.IsNearlyZero() ? FVector::ForwardVector : Axis.GetSafeNormal();
	WobbleElapsed = 0.0f;
	SetActorTickEnabled(true);

	//흔들림과 같은 멀티캐스트에서 재생 → 모두에게 같은 순간 들림. 크기/거리 감쇠는 사운드 에셋이 정함
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, PunchTarget->GetComponentLocation());
	}
}

void AYKPunchingStand::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	WobbleElapsed += DeltaSeconds;
	if (WobbleElapsed >= WobbleSeconds)
	{
		WobblePivot->SetRelativeRotation(FQuat::Identity);
		SetActorTickEnabled(false);
		return;
	}

	//왕복하면서 점점 작아지는 기울기. 남은 비율의 제곱으로 줄여서 끝에 부드럽게 멈춤
	const float Remaining = 1.0f - WobbleElapsed / WobbleSeconds;
	const float AngleDegrees = WobbleAngle * Remaining * Remaining * FMath::Sin(UE_TWO_PI * WobbleFrequency * WobbleElapsed);
	//축은 월드 기준이라 액터 회전을 빼서 메시 기준으로 바꿈
	const FVector LocalAxis = GetActorTransform().InverseTransformVectorNoScale(WobbleAxis);
	WobblePivot->SetRelativeRotation(FQuat(LocalAxis, FMath::DegreesToRadians(AngleDegrees)));
}
