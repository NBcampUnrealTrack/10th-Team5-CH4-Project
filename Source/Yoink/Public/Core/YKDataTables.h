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
	Dancing = 5,
	//전기총 감전. 기절(Stunned)과 따로 두어 주먹·대시·미믹 기절 시간에 영향을 주지 않음
	//지속시간은 DT_YKStatusEffect 대신 맞은 캐릭터의 DT_CharacterStats(ShockDurationSeconds)에서 읽음
	Shocked = 6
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
	int32 StatusEffectCount = 0;

};

// ---------------------------------------------------------------
// 캐릭터 수치 (플레이어)
// ---------------------------------------------------------------

//DT_CharacterStats의 한 줄임. 행 이름은 캐릭터 종류임 (예: TuxedoCat)
//기본값은 DT로 옮기기 전 코드 값과 같음. DT나 행이 없으면 이 값과 같은 코드 기본값을 그대로 씀
//다른 DT처럼 표에서 칸마다 값이 보이게 평평하게 둠. Row Editor에서는 Category별로 접고 펼 수 있음
USTRUCT(BlueprintType)
struct FYKCharacterStatsRow : public FTableRowBase
{
	GENERATED_BODY()

	//걷기 최고 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float MaxWalkSpeed = 600.0f;

	//점프 순간 위로 뜨는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float JumpZVelocity = 900.0f;

	//중력 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float GravityScale = 2.0f;

	//공중에서 방향을 바꾸는 정도임. 0~1
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirControl = 1.0f;

	//공중 수평 마찰임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float FallingLateralFriction = 4.0f;

	//달리기 속도 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	//달리는 동안 초당 쓰는 스태미나임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.0"))
	float SprintStaminaCostPerSecond = 100.0f / 4.2f;

	//물건을 들고 달릴 때 무게 1당 늘어나는 스태미나 소모 비율임. 0.02면 무게 60(가장 무거운 3개)에서 2.2배로 닳음. 무기는 무게에 넣지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0.0"))
	float CarrySprintStaminaPerWeight = 0.02f;

	//벽에서 미끄러지는 최고 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.0"))
	float WallSlideSpeed = 140.0f;

	//벽 점프 때 벽에서 밀려나는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.0"))
	float WallJumpOutSpeed = 180.0f;

	//벽 점프 때 위로 뜨는 속도를 점프 속도에 곱하는 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.0"))
	float WallJumpUpSpeedMultiplier = 0.9f;

	//최대 약화 시 벽점프 높이가 빈손 높이에서 차지하는 비율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.1", ClampMax = "1"))
	float WallJumpCarryMinHeightRatio = 0.4f;

	//벽점프가 최소 높이에 도달하는 운반 무게임. 단위는 아이템 무게 단위임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "1"))
	float WallJumpCarryFullWeight = 60.0f;

	//매달린 채 옆으로 움직이는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.0"))
	float LedgeShimmySpeed = 80.0f;

	//매달린 곳에서 올라가는 데 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.01"))
	float LedgeClimbDuration = 1.1f;

	//턱을 잡는 순간 턱 윗면이 캡슐 중심보다 이만큼 위에 오도록 높이를 맞춤. 매달린 애니메이션의 손이 턱에 닿게 조정하는 값임. 단위는 cm임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall")
	float LedgeHangTopOffset = 50.0f;

	//올라가기 전체 시간 중 위로 오르기 시작하는 지점(0~1). 그 전까지는 제자리에서 애니메이션이 팔로 당기는 동작을 보여 줌
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float LedgeClimbLiftStart = 0.0f;

	//올라가기 전체 시간 중 위로 다 올라가는 지점(0~0.85). 이후 끝까지는 턱 위로 앞으로 들어감. 앞으로 들어갈 시간이 없으면 끝에서 순간이동하므로 0.85까지만 씀
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wall", meta = (ClampMin = "0.1", ClampMax = "0.85"))
	float LedgeClimbLiftEnd = 0.8f;

	//최대 스태미나임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "1.0"))
	float MaxStamina = 100.0f;

	//안 쓸 때 초당 회복량임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float StaminaRecoveryRate = 20.0f;

	//다 쓴 뒤 회복 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "1.0"))
	float ExhaustedRecoveryMultiplier = 2.0f;

	//든 무게 1당 줄어드는 속도 비율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CarrySpeedLossPerWeight = 0.01f;

	//물건을 들었을 때 최저 속도 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarryMinSpeedMultiplier = 0.4f;

	//간식·음료를 먹는 데 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float UseSeconds = 1.0f;

	//무기를 줍는 데 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float WeaponPickupSeconds = 0.4f;

	//상대 팀 아지트 안 물건을 줍는 데 걸리는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float EnemyDepositPickupSeconds = 3.0f;

	//같이 훔칠 때 인원수에 거는 지수임. 1이면 인원수만큼 빨라짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CoopPickupExponent = 0.75f;

	//E를 이 시간보다 짧게 누르면 내려놓기, 길게 누르면 줍기·먹기임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0.01"))
	float InteractTapSeconds = 0.4f;

	//맞은 순간부터 다시 맞지 않는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.01"))
	float HitInvincibleSeconds = 2.0f;

	//전기총에 감전된 시간임. 맞닿아 옮은 감전도 처음 감전된 사람과 같은 시각에 풀림. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.1"))
	float ShockDurationSeconds = 4.0f;

	//공격할 때 앞으로 내딛는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float AttackLungeSpeed = 2300.0f;

	//근접 무기 모션 재생 속도임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.1"))
	float MeleePlayRate = 0.8f;

	//원거리 무기 모션 재생 속도임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.1"))
	float RangedPlayRate = 1.0f;

	//칼 찌르기 모션에서 앞으로 내딛는 프레임임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
	int32 SwordAttackLungeFrame = 17;

	//칼 베기 모션에서 앞으로 내딛는 프레임임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
	int32 SwordSlashLungeFrame = 5;

	//주먹 모션 재생 속도임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0.1"))
	float PunchPlayRate = 0.75f;

	//주먹 쿨다운임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0.0"))
	float PunchCooldownSeconds = 4.0f;

	//주먹 판정이 켜지는 프레임임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0"))
	int32 PunchHitStartFrame = 14;

	//주먹 판정이 꺼지는 프레임임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0"))
	int32 PunchHitEndFrame = 29;

	//주먹 판정 박스의 앞뒤·좌우 반 크기임. 단위는 cm임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0.0"))
	float PunchHitBoxExtent = 30.0f;

	//주먹 판정 박스의 위아래 반 크기임. 단위는 cm임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch", meta = (ClampMin = "0.0"))
	float PunchHitBoxHalfHeight = 55.0f;

	//주먹에 맞은 상대에게 거는 상태임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch")
	EYKStatusEffect PunchStatusEffect = EYKStatusEffect::Stunned;

	//주먹으로 같은 팀을 때렸을 때도 아이템을 떨어뜨릴지임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch")
	bool bPunchDropsTeammateItem = true;

	//피격 깜빡임 처음 간격임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch|Flash", meta = (ClampMin = "0.01"))
	float PunchFlashBlinkSeconds = 0.13f;

	//피격 깜빡임 마지막 간격임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch|Flash", meta = (ClampMin = "0.01"))
	float PunchFlashEndBlinkSeconds = 0.13f;

	//피격 깜빡임 처음 밝기임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch|Flash", meta = (ClampMin = "0.0"))
	float PunchFlashMaxAmount = 1.0f;

	//피격 깜빡임 마지막 밝기를 처음 밝기에 곱하는 비율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Punch|Flash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PunchFlashEndAmountRatio = 0.1f;

	//대시 중 수평 속도임. 단위는 cm/s임. 속도 × 시간이 대시 거리임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0"))
	float DashSpeed = 1200.0f;

	//대시가 이어지는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.01"))
	float DashDuration = 0.25f;

	//대시 한 번에 쓰는 스태미나를 최대 스태미나에 대한 비율로 정함. 이만큼 남아 있어야 대시할 수 있음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashStaminaCostRatio = 0.6f;

	//대시 직후 스태미나 회복 속도 배율임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashRecoveryMultiplier = 0.25f;

	//대시 직후 회복이 느려지는 시간임. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0"))
	float DashRecoverySeconds = 3.0f;

	//최대 개수(3개)를 들었을 때 대시 거리 배율임. 그보다 적게 들면 개수에 비례해 줄어듦. 0.5면 1개 83%, 2개 67%, 3개 50%
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashCarryDistanceScale = 0.5f;

	//이 개수 이상 들고 대시하면 마지막에 든 물건을 떨어뜨림
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "1"))
	int32 DashDropItemCount = 2;

	//박치기에 맞은 상대가 대시 방향으로 밀려나는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0"))
	float DashKnockbackSpeed = 900.0f;

	//박치기에 맞은 상대가 위로 뜨는 속도임. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0"))
	float DashKnockbackUpSpeed = 300.0f;

	//밀려난 뒤 기절이 걸리기까지의 시간임. 기절하면 이동이 멈춰서 밀려나는 동안은 기다림. 단위는 초임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash", meta = (ClampMin = "0.0"))
	float DashStunDelay = 0.25f;

	//원거리 무기 투사체가 날아가는 속도임. 쏜 캐릭터의 값을 씀. 단위는 cm/s임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "100.0"))
	float ProjectileSpeed = 1050.0f;

	//투사체 중력 배율임. 0이면 직선, 클수록 많이 휘어 떨어짐. 쏠 때 평지에서 사거리쯤에 떨어지도록 위로 띄우는 각도를 자동으로 맞춤
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.0"))
	float ProjectileGravityScale = 0.5f;

	//투사체 지름임. 보이는 공 크기와 맞는 판정 크기를 함께 정함. 단위는 cm임
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "5.0"))
	float ProjectileDiameter = 28.0f;

	//판정 크기 배율임. 판정 지름 = ProjectileDiameter × 이 값. 1이면 보이는 공과 같고, 1보다 크면 맞히기 쉬워짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float ProjectileHitScale = 1.0f;
};
USTRUCT(BlueprintType)
struct FYKTrapSkillRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trap")
    FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trap")
    TSoftObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trap")
    TSoftClassPtr<AActor> PlaceClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trap", meta=(ClampMin="1"))
    int32 MaxCharges = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trap", meta=(ClampMin="0.1"))
    float RechargeSeconds = 15.f;
};
