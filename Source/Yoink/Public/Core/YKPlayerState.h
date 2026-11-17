#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Core/YKDataTables.h"
#include "YKPlayerState.generated.h"

//플레이어별 공통 정보를 담는 기반 클래스
UCLASS()
class YOINK_API AYKPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
    //서버에서 이 플레이어의 팀을 정하기
    void AssignTeam(EYKTeam NewTeamId);

    //팀이 없으면 EYKTeam::None
    EYKTeam GetTeamId() const { return TeamId; }

    //이 플레이어의 준비/대기를 바꾸기 서버에서만 동작, 클라는 CTS_ChangeReady로 요청
    void ChangeReady(bool bNewReady);

    //로비에서 준비를 눌렀으면 true
    bool IsReady() const { return bIsReady; }

    //hud희중 dayphase전용 작전선택
    // 작전 선택 변경 (서버에서만 실행)
    void SetStrategy(EYKStrategy NewStrategy);

    // 현재 선택한 작전 반환
    EYKStrategy GetStrategy() const { return Strategy; }

    //이 플레이어를 방장으로 정하거나 해제하기. 서버에서만 동작
    void ChangeLeader(bool bNewLeader);

    //맵이 바뀔 때 엔진이 부름. 로비에서 정한 팀을 경기 맵의 새 PlayerState로 넘김(Seamless Travel)
    virtual void CopyProperties(APlayerState* PlayerState) override;

    //방장이면 true. 방장은 준비 대신 게임 시작 버튼
    bool IsLeader() const { return bIsLeader; }


private:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    //로비 준비 상태. 서버만 바꾸고 모든 클라에 복제
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
    bool bIsReady = false;

    //방장 여부. 로비에 처음 들어온 사람, 나가면 다음 사람에게 넘어감
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
    bool bIsLeader = false;

//팀 번호.  YKDataTables.h의 EYKTeam 사용
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Team", meta = (AllowPrivateAccess = "true"))
    EYKTeam TeamId = EYKTeam::None;

    //hud희중 dayphase전용 작전선택
    // 플레이어별 작전 선택 정보
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Strategy",
        meta = (AllowPrivateAccess = "true"))
    EYKStrategy Strategy = EYKStrategy::None;
};
