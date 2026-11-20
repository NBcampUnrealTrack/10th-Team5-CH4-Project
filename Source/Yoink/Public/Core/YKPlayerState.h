#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Core/YKDataTables.h"
#include "YKPlayerState.generated.h"

class UVOIPTalker;
class USoundAttenuation;

//누리 서버: 보이스 채널. 말하는 동안 누구에게 어떻게 들리는지
UENUM(BlueprintType)
enum class EYKVoiceChannel : uint8
{
    None,   //말 안 함
    All,    //모두에게. 거리에 따라 작아짐 (V)
    Team    //같은 팀에게만. 거리 상관없이 같은 크기 (B)
};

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

    //누리 서버: 지금 말하는 채널 바꾸기. 서버에서만 동작, 클라는 CTS_ChangeVoiceChannel로 요청
    void ChangeVoiceChannel(EYKVoiceChannel NewVoiceChannel);

    //말 안 하면 EYKVoiceChannel::None
    EYKVoiceChannel GetVoiceChannel() const { return VoiceChannel; }

private:
    //누리 서버: 채널이 바뀌면 내 PC에서 이 사람 목소리를 거리 감쇠로 들을지(전체) 그냥 들을지(팀) 정함
    UFUNCTION()
    void OnRep_VoiceChannel();

    //지금 말하는 채널. 서버만 바꾸고 모든 클라에 복제
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_VoiceChannel, Category = "Voice", meta = (AllowPrivateAccess = "true"))
    EYKVoiceChannel VoiceChannel = EYKVoiceChannel::None;

    //이 사람 목소리를 내 PC에서 어디서 어떻게 재생할지 정하는 엔진 객체. 클라마다 따로 만듦
    UPROPERTY(Transient)
    TObjectPtr<UVOIPTalker> VoiceTalker;

    //전체 채널 거리 감쇠 설정. 처음 쓸 때 코드로 만듦 (에셋 없음)
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> AllChannelAttenuation;

    //팀 채널용 "감쇠 끔" 설정. nullptr을 넣으면 엔진이 전에 쓴 감쇠를 그대로 둬서 따로 만듦 (OnlineSubsystemUtils.cpp 214)
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> TeamChannelAttenuation;

    //전체 채널: 이 거리(cm)까지는 원래 크기
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Voice", meta = (AllowPrivateAccess = "true"))
    float AllChannelFullVolumeRadius = 1000.0f;

    //전체 채널: 원래 크기 거리에서 이만큼(cm) 더 가면 안 들림
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Voice", meta = (AllowPrivateAccess = "true"))
    float AllChannelFalloffDistance = 4000.0f;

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
