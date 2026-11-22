#include "AI/Police/YKAIPoliceAnimInstance.h"

#include "AI/Base/YKAICharacter.h"

void UYKAIPoliceAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	//에디터 미리보기에는 경찰이 없어서 대기 모션으로 둠
	const AYKAICharacter* OwnerCharacter = Cast<AYKAICharacter>(TryGetPawnOwner());
	if (!OwnerCharacter)
	{
		bShouldMove = false;
		bIsLookingAround = false;
		return;
	}

	//속도는 이동 복제로 클라이언트에도 오므로 속도만 봄
	bShouldMove = OwnerCharacter->GetVelocity().Size2D() > MovementThreshold;
	bIsLookingAround = OwnerCharacter->IsLookingAround();
}
