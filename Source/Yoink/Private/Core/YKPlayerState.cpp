#include "Core/YKPlayerState.h"
#include "Net/UnrealNetwork.h"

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