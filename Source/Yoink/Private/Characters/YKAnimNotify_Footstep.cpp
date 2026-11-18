#include "Characters/YKAnimNotify_Footstep.h"

#include "Characters/YKPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UYKAnimNotify_Footstep::UYKAnimNotify_Footstep()
{
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultStep(
		TEXT("/Game/AYoink/Audio/SC_CatFootstep_Default.SC_CatFootstep_Default"));
	PreviewSound = DefaultStep.Object;
}

void UYKAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (!MeshComp)
	{
		return;
	}

	if (AYKPlayerCharacter* Character = Cast<AYKPlayerCharacter>(MeshComp->GetOwner()))
	{
		Character->PlayFootstep();
		return;
	}

	//애니메이션 에디터에서도 타이밍을 들어 볼 수 있게 기본 발소리를 냄
	if (PreviewSound && MeshComp->GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(MeshComp->GetWorld(), PreviewSound, MeshComp->GetComponentLocation());
	}
}

FString UYKAnimNotify_Footstep::GetNotifyName_Implementation() const
{
	return TEXT("Footstep");
}
