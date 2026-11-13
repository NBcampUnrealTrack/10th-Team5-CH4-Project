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


private:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    //팀 번호.  YKDataTables.h의 EYKTeam 사용
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Team", meta = (AllowPrivateAccess = "true"))
    EYKTeam TeamId = EYKTeam::None;
};
