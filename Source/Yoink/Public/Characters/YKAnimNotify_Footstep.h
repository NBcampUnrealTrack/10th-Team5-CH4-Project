#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "YKAnimNotify_Footstep.generated.h"

class USoundBase;

//발이 닿는 프레임에 넣는 발소리 노티파이임. 어떤 소리를 낼지는 캐릭터가 고름(물건을 들면 운반용 소리)
UCLASS(meta = (DisplayName = "Footstep"))
class YOINK_API UYKAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:
	UYKAnimNotify_Footstep();

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

private:
	//애니메이션 에디터 미리보기처럼 플레이어 캐릭터가 아닐 때 들려줄 소리임
	UPROPERTY(EditAnywhere, Category = "Footstep")
	TObjectPtr<USoundBase> PreviewSound;
};
