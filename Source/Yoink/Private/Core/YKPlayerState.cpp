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

void AYKPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AYKPlayerState, bIsReady);
    
    DOREPLIFETIME(AYKPlayerState, TeamId);
}