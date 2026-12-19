#include "NWSPlayerState.h"

#include "Net/UnrealNetwork.h"

ANWSPlayerState::ANWSPlayerState()
{
}

void ANWSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ANWSPlayerState, RoleId);
	DOREPLIFETIME(ANWSPlayerState, bIsHost);
}

bool ANWSPlayerState::IsKiller() const
{
	return RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
}
