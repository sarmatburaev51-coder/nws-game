#include "NWSMultiplayerGameState.h"

#include "Net/UnrealNetwork.h"

ANWSMultiplayerGameState::ANWSMultiplayerGameState()
{
	LobbyName = TEXT("\u041B\u041E\u0411\u0411\u0418");
}

void ANWSMultiplayerGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ANWSMultiplayerGameState, LobbyName);
	DOREPLIFETIME(ANWSMultiplayerGameState, MaxPlayers);
	DOREPLIFETIME(ANWSMultiplayerGameState, bCountdownActive);
	DOREPLIFETIME(ANWSMultiplayerGameState, CountdownSeconds);
	DOREPLIFETIME(ANWSMultiplayerGameState, PartsCollected);
	DOREPLIFETIME(ANWSMultiplayerGameState, PartsLoaded);
	DOREPLIFETIME(ANWSMultiplayerGameState, bPanelRepaired);
	DOREPLIFETIME(ANWSMultiplayerGameState, bPoliceCalled);
	DOREPLIFETIME(ANWSMultiplayerGameState, bPoliceTimerActive);
	DOREPLIFETIME(ANWSMultiplayerGameState, PoliceSecondsRemaining);
	DOREPLIFETIME(ANWSMultiplayerGameState, bMatchEnded);
	DOREPLIFETIME(ANWSMultiplayerGameState, WinnerTeam);
	DOREPLIFETIME(ANWSMultiplayerGameState, EndReason);
	DOREPLIFETIME(ANWSMultiplayerGameState, TotalSurvivors);
	DOREPLIFETIME(ANWSMultiplayerGameState, AliveSurvivors);
	DOREPLIFETIME(ANWSMultiplayerGameState, PhonePanel);
}
