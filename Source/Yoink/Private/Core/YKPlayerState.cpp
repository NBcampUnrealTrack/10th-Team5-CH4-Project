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