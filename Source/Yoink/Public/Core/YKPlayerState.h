#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "YKPlayerState.generated.h"

//플레이어별 공통 정보를 담는 기반 클래스임
UCLASS()
class YOINK_API AYKPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
    //서버에서 이 플레이어의 팀을 정함. GameMode가 접속 때 부름
    void AssignTeam(int32 NewTeamId);

    //팀이 없으면 INDEX_NONE(-1)
    int32 GetTeamId() const { return TeamId; }


private:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    //팀 번호. 0부터 시작하고 INDEX_NONE(-1)은 아직 팀이 없다는 뜻임
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Team", meta = (AllowPrivateAccess = "true"))
    int32 TeamId = INDEX_NONE;
};
