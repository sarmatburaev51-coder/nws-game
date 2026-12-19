#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "NWSMultiplayerGameState.generated.h"

class ANWSPhonePanel;

/** Replicated lobby / early multiplayer match state. */
UCLASS()
class NWS_API ANWSMultiplayerGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ANWSMultiplayerGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	FString LobbyName;

	UPROPERTY(Replicated)
	int32 MaxPlayers = 2;

	UPROPERTY(Replicated)
	bool bCountdownActive = false;

	UPROPERTY(Replicated)
	int32 CountdownSeconds = 0;

	// ---- Match gameplay state (server-authoritative) ----
	UPROPERTY(Replicated)
	int32 PartsCollected = 0;

	UPROPERTY(Replicated)
	int32 PartsLoaded = 0;

	UPROPERTY(Replicated)
	bool bPanelRepaired = false;

	UPROPERTY(Replicated)
	bool bPoliceCalled = false;

	UPROPERTY(Replicated)
	bool bPoliceTimerActive = false;

	UPROPERTY(Replicated)
	int32 PoliceSecondsRemaining = 0;

	UPROPERTY(Replicated)
	bool bMatchEnded = false;

	UPROPERTY(Replicated)
	FString WinnerTeam;

	UPROPERTY(Replicated)
	FString EndReason;

	UPROPERTY(Replicated)
	int32 TotalSurvivors = 0;

	UPROPERTY(Replicated)
	int32 AliveSurvivors = 0;

	UPROPERTY(Replicated)
	TObjectPtr<ANWSPhonePanel> PhonePanel;
};
