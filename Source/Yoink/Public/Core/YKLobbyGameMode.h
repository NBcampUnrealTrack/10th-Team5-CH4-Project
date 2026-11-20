#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/YKDataTables.h"
#include "Core/YKSessionSubsystem.h"
#include "YKLobbyGameMode.generated.h"

//로비 맵 규칙. 접속 인원을 세고, 다 모이면 모두를 게임 맵으로 서버 트래블함
UCLASS()
class YOINK_API AYKLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AYKLobbyGameMode();

	//인원이 다 모였으면 게임 맵으로 이동함. PlayerController의 CTS_StartMatch가 부를 예정
	void TravelToMatch();

	//누리 서버: 로비 샌드백(AYKPunchingStand)을 친 사람을 그 팀으로 바꿈. 그 팀이 이미 팀당 정원(3명)이면 안 바꿈
	void ChangePlayerTeam(APlayerController* PlayerController, EYKTeam NewTeam);

private:
	virtual void BeginPlay() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	//경기 끝나고 Seamless Travel로 돌아온 사람. PostLogin 대신 엔진이 부름
	virtual void HandleSeamlessTravelPlayer(AController*& TravelingController) override;

	//방장이 없으면 이 사람을 방장으로
	void AssignLeaderIfMissing(APlayerController* NewPlayer);

	//팀 0과 팀 1 중 사람이 적은 팀(들어온 순서대로) 같으면 팀 0
	EYKTeam GetLeastPopulatedTeam() const;

	//방 목록(스팀 세션) 서브시스템. 없으면 nullptr
	UYKSessionSubsystem* GetSessionSubsystem() const;

	//서브시스템의 방 이름/코드/비공개 여부를 로비 GameState에 넣어 클라에 보이게 함
	void ShareRoomInfo();

	//게임 맵으로 넘어가는 데 필요한 인원
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
	int32 RequiredPlayerCount = 6;

	//서버 트래블할 게임 맵 경로 (임시 맵)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby", meta = (AllowPrivateAccess = "true"))
	FString MatchMapPath = TEXT("/Game/AYoink/Maps/L_Match");
};
