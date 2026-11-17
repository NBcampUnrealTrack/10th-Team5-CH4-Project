#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YKDataTables.generated.h"

class UNiagaraSystem;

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
	//기존 에셋에 저장된 춤 상태 값 5를 유지함
	Dancing = 5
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

	//걸려 있는 동안 머리 위에 띄울 파티클임. 플레이어·경찰이 같은 파티클을 씀. 비어 있으면 띄우지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Status Effect")
	TObjectPtr<UNiagaraSystem> Particle;
};

// ---------------------------------------------------------------
// 게임 진행·팀·아이템 (YKTypes.h에서 옮겨 올 자리)
// ---------------------------------------------------------------

// 게임 진행 날짜
UENUM(BlueprintType)
enum class EYKPhase : uint8
{
    NotStarted UMETA(DisplayName = "Not Started"),

    FirstDay UMETA(DisplayName = "First Day"),

    FirstNight UMETA(DisplayName = "First Night"),

    SecondNight UMETA(DisplayName = "Second Day"),

    SecondDay UMETA(DisplayName = "Second Night"),

    ThirdDay UMETA(DisplayName = "Third Day"),

    ThirdNight UMETA(DisplayName = "Third Night"),

    Finished UMETA(DisplayName = "Finished")
};

// 팀 구분
UENUM(BlueprintType)
enum class EYKTeam : uint8
{
    Team0,
    Team1,
    None
};

// 아이템 상태
UENUM(BlueprintType)
enum class EYKItemState : uint8
{
    //Idle,
    //BeingStolen,
    //Carried,
    //Deposited,
    World,          // 월드에 배치된 상태
    BeingStolen,    // 누군가 훔치는 중
    Carried,        // 플레이어가 운반 중
    Dropped,        // 플레이어가 떨어뜨린 상태
    Deposited       // 기지에 반납된 상태
};

UENUM(BlueprintType)
enum class EYKMatchResult : uint8
{
    Undecided UMETA(DisplayName = "Undecided"),
    Team0Win UMETA(DisplayName = "Team 0 Win"),
    Team1Win UMETA(DisplayName = "Team 1 Win"),
    Draw UMETA(DisplayName = "Draw")
};

// 무기 종류
UENUM(BlueprintType)
enum class EYKWeaponType : uint8
{
    None UMETA(DisplayName = "None"),
    Melee UMETA(DisplayName = "Melee"),
    Ranged UMETA(DisplayName = "Ranged")
};

//dayphase 작전선택 상태
UENUM(BlueprintType)
enum class EYKStrategy : uint8
{
    None,
    Defense,
    Attack,
    Farming
};


// 아이템 및 무기 통합 데이터
USTRUCT(BlueprintType)
struct FYKItemData : public FTableRowBase
{
    GENERATED_BODY()

public:

    // 아이템 이름
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText ItemName;

    // 기본 아이템 가치
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 ItemValue = 0;

    // 기본 아이템 무게
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 ItemWeight = 0;

    // 아이템 줍는시간
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float ItemGetTime = 0.0f;
    
    // 무기 종류
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EYKWeaponType WeaponType = EYKWeaponType::None;

    // 무기 공격력(없어도됨 추후에 스턴시간으로 바뀌어도 괜찮을듯)
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 WeaponDamage = 0;

    // 공격 간격
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float AttackInterval = 0.0f;

    // 최대 내구도
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 MaxDurability = 0;

    // 공격당 내구도 소모량
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 DurabilityCost = 0;

    // 공격 사거리
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 AttackRange = 0;

    // 공격 판정 반경(삭제됨)
    /*UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 AttackRadius = 0;*/

    //맞은 대상에게 거는 상태이상임. None이면 맞아도 아무 일이 없음
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EYKStatusEffect HitStatusEffect = EYKStatusEffect::None;

    //두 손으로 드는 무기인지임. 애니메이션이 두 손 모션이나 왼손 IK를 고를 때 씀
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bTwoHanded = false;
};

// ---------------------------------------------------------------
// 경기 결과 데이터
// ---------------------------------------------------------------

// 페이즈별 팀 결과
USTRUCT(BlueprintType)
struct FPhaseResult
{
    GENERATED_BODY()

    // 종료된 페이즈
    UPROPERTY(BlueprintReadOnly)
    EYKPhase Phase = EYKPhase::NotStarted;

    // Team0 누적 점수
    UPROPERTY(BlueprintReadOnly)
    int32 Team0Score = 0;

    // Team1 누적 점수
    UPROPERTY(BlueprintReadOnly)
    int32 Team1Score = 0;

    // 해당 페이즈 승리 팀
    UPROPERTY(BlueprintReadOnly)
    EYKTeam WinnerTeam = EYKTeam::None;
};


// 플레이어별 경기 통계
USTRUCT(BlueprintType)
struct FPlayerStatistics
{
    GENERATED_BODY()

    // 플레이어 고유 ID
    UPROPERTY(BlueprintReadOnly)
    FString PlayerID;

    // 플레이어 이름
    UPROPERTY(BlueprintReadOnly)
    FString PlayerName;

    // 훔친 물건의 총 가치
    UPROPERTY(BlueprintReadOnly)
    int32 StolenValue = 0;

    // 기절시킨 플레이어 수
    UPROPERTY(BlueprintReadOnly)
    int32 KnockdownCount = 0;
};