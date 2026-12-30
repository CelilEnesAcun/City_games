#include "Game/CityPlayerState.h"

#include "Net/UnrealNetwork.h"

void ACityPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(ACityPlayerState, CityPlayerId);
    DOREPLIFETIME(ACityPlayerState, TileIndex);
    DOREPLIFETIME(ACityPlayerState, Balance);
    DOREPLIFETIME(ACityPlayerState, OwnedPropertyCount);
    DOREPLIFETIME(ACityPlayerState, PropertyValue);
    DOREPLIFETIME(ACityPlayerState, NetWorth64);
    DOREPLIFETIME(ACityPlayerState, bIsHost);
    DOREPLIFETIME(ACityPlayerState, bBankrupt);
    DOREPLIFETIME(ACityPlayerState, bDisconnected);
}
