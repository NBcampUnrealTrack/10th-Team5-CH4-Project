#include "Core/YKPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Net/VoiceConfig.h"
#include "Sound/SoundAttenuation.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void AYKPlayerState::AssignTeam(EYKTeam NewTeamId)
{
    if (!HasAuthority())
    {
        return;
    }

    TeamId = NewTeamId;
}

void AYKPlayerState::ChangeReady(bool bNewReady)
{
    if (!HasAuthority())
    {
        return;
    }

    bIsReady = bNewReady;
}

void AYKPlayerState::ChangeLeader(bool bNewLeader)
{
    if (!HasAuthority())
    {
        return;
    }

    bIsLeader = bNewLeader;
}

void AYKPlayerState::ChangeVoiceChannel(EYKVoiceChannel NewVoiceChannel)
{
    if (!HasAuthority())
    {
        return;
    }

    VoiceChannel = NewVoiceChannel;
}

void AYKPlayerState::OnRep_VoiceChannel()
{
    //내 목소리는 내 PC에서 재생하지 않으니 설정할 것 없음
    const APlayerController* OwningPlayerController = GetPlayerController();
    if (OwningPlayerController != nullptr && OwningPlayerController->IsLocalController())
    {
        return;
    }

    //엔진이 말하는 사람을 스팀 ID로 찾으므로 ID가 있어야 함
    if (!GetUniqueId().IsValid())
    {
        return;
    }

    //엔진은 말이 시작될 때마다 이 사람의 Talker 설정을 읽어 재생함 (VoiceEngineImpl.cpp 596~600)
    if (VoiceTalker == nullptr)
    {
        VoiceTalker = UVOIPTalker::CreateTalkerForPlayer(this);
    }

    if (AllChannelAttenuation == nullptr)
    {
        AllChannelAttenuation = NewObject<USoundAttenuation>(this);
        AllChannelAttenuation->Attenuation.bAttenuate = true;
        AllChannelAttenuation->Attenuation.bSpatialize = true;
        AllChannelAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        AllChannelAttenuation->Attenuation.AttenuationShapeExtents = FVector(AllChannelFullVolumeRadius, 0.0f, 0.0f);
        AllChannelAttenuation->Attenuation.FalloffDistance = AllChannelFalloffDistance;
    }

    if (TeamChannelAttenuation == nullptr)
    {
        TeamChannelAttenuation = NewObject<USoundAttenuation>(this);
        TeamChannelAttenuation->Attenuation.bAttenuate = false;
        TeamChannelAttenuation->Attenuation.bSpatialize = false;
    }

    //엔진은 말하는 사람마다 재생 컴포넌트를 재사용하고, nullptr 설정은 덮어쓰지 않음 (OnlineSubsystemUtils.cpp 188, 214)
    //그래서 비우지 않고 매번 둘 중 하나를 꼭 넣음. 전체: 캐릭터 위치에서 거리 감쇠. 팀: 감쇠와 방향 없이 원래 크기
    APawn* TalkerPawn = GetPawn();
    const bool bUseDistance = VoiceChannel == EYKVoiceChannel::All && TalkerPawn != nullptr;
    if (TalkerPawn != nullptr)
    {
        VoiceTalker->Settings.ComponentToAttachTo = TalkerPawn->GetRootComponent();
    }
    VoiceTalker->Settings.AttenuationSettings = bUseDistance ? AllChannelAttenuation.Get() : TeamChannelAttenuation.Get();
}

void AYKPlayerState::CopyProperties(APlayerState* PlayerState)
{
    Super::CopyProperties(PlayerState);

    //PlayerState는 맵이 바뀌면 새로 만들어지므로 팀 값을 새 쪽에 넘겨 주는 과정
    AYKPlayerState* NewPlayerState = Cast<AYKPlayerState>(PlayerState);
    if (NewPlayerState == nullptr)
    {
        return;
    }

    NewPlayerState->TeamId = TeamId;
    UE_LOG(LogTemp, Log, TEXT("[Travel] %s 님이 %s 팀으로 경기에 참가합니다."), *GetPlayerName(), *UEnum::GetValueAsString(TeamId));
}

void AYKPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AYKPlayerState, bIsReady);

    DOREPLIFETIME(AYKPlayerState, bIsLeader);
    
    DOREPLIFETIME(AYKPlayerState, TeamId);

    DOREPLIFETIME(AYKPlayerState, Strategy);

    DOREPLIFETIME(AYKPlayerState, VoiceChannel);
}

//hud희중 dayphase전용 작전선택
void AYKPlayerState::SetStrategy(EYKStrategy NewStrategy)
{
    if (!HasAuthority())
    {
        return;
    }

    Strategy = NewStrategy;
}