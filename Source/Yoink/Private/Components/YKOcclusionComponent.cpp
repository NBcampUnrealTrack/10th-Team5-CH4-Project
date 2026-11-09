#include "Components/YKOcclusionComponent.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "UObject/ConstructorHelpers.h"

UYKOcclusionComponent::UYKOcclusionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	//카메라 이동이 끝난 뒤 위치를 넘겨야 구멍이 한 프레임 늦지 않음
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> CollectionFinder(
		TEXT("/Game/AYoink/Materials/Occlusion/MPC_YKOcclusion.MPC_YKOcclusion"));
	if (CollectionFinder.Succeeded())
	{
		OcclusionCollection = CollectionFinder.Object;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[Occlusion] MPC_YKOcclusion could not be loaded."));
	}
}

void UYKOcclusionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	//MPC는 월드마다 따로라서 자기 화면의 플레이어 값만 넘김
	const APawn* Pawn = GetOwner<APawn>();
	if (!OcclusionCollection || !Pawn || !Pawn->IsLocallyControlled())
	{
		return;
	}

	if (const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, OcclusionCollection, TEXT("PlayerPosition"), FLinearColor(Pawn->GetActorLocation()));
		UKismetMaterialLibrary::SetVectorParameterValue(this, OcclusionCollection, TEXT("CameraPosition"), FLinearColor(Camera->GetComponentLocation()));
	}
}
