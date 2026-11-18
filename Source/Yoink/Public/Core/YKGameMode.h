#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "YKGameMode.generated.h"

class APlayerStart;
enum class EYKTeam : uint8;

//인게임 GameMode 공용 뼈대임. 클래스 연결과 스폰을 맡고, 모드별 규칙은 자식 클래스(AYKStealGameMode 등)가 맡음
UCLASS()
class YOINK_API AYKGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AYKGameMode();

protected:
    //팀 수는 계획 상 모드 3개 전부 다 2팀이므로 2팀으로 설정했습니다
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Team")
    int32 NumTeams = 2;

private:
    //경기 중 입장 검문. 판정은 SessionSubsystem (경기 중이면 "이미 게임 중인 방입니다.")
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

    //인원이 가장 적은 팀 번호를 돌려줌. 같으면 낮은 번호로
    EYKTeam GetLeastPopulatedTeamId() const;

    //이 PlayerStart가 이미 다른 플레이어 자리로 정해졌는지 확인함
    bool IsPlayerStartTaken(const APlayerStart* PlayerStart) const;
};
