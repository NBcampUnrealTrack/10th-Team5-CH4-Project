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

void AYKPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AYKPlayerState, TeamId);
}