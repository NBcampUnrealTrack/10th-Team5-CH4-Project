#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YKDataTables.generated.h"

//게임에서 쓰는 종류(enum)와 데이터 테이블 행 구조체를 모아 둠
//새 데이터 테이블은 FTableRowBase를 상속한 행 구조체를 여기에 추가하고, 에디터에서 그 구조체로 DT 에셋을 만듦

// ---------------------------------------------------------------
// 상태이상
// ---------------------------------------------------------------

UENUM(BlueprintType)
enum class EYKStatusEffect : uint8
{
	None,
	Ragdoll,
	Frozen,
	Stunned,
	Bound,
	Dancing
};

//DT_YKStatusEffect의 한 줄임. 행 이름은 EYKStatusEffect 이름과 같게 둠 (예: Ragdoll)
USTRUCT(BlueprintType)
struct FYKStatusEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	//걸린 뒤 풀리기까지 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	//래그돌만 씀. 데미지 1당 수평으로 날아가는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float LaunchSpeedPerDamage = 0.0f;

	//래그돌만 씀. 수평 속도에 이 비율을 곱해 위로 띄움
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect", meta = (ClampMin = "0.0"))
	float LaunchUpRatio = 0.0f;
};

// ---------------------------------------------------------------
// 게임 진행·팀·아이템 (YKTypes.h에서 옮겨 올 자리)
// ---------------------------------------------------------------
