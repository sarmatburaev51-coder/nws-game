#pragma once

#include "CoreMinimal.h"
#include "NWSGameMode.h"
#include "TimerManager.h"
#include "NWSLobbyGameMode.generated.h"

/**
 * Authoritative pre-game lobby. Players connect here via LAN session or direct
 * IP; the host may start when at least two players are present.
 */
UCLASS()
class NWS_API ANWSLobbyGameMode : public ANWSGameMode
{
	GENERATED_BODY()

public:
	ANWSLobbyGameMode();

	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** Called from the host's ServerRequestStartMatch RPC. */
	void TryStartMatch(APlayerController* RequestingPlayer);

private:
	void TickCountdown();

	FTimerHandle CountdownTimerHandle;
	double CountdownEndTime = 0.0;
	bool bCountdownRunning = false;
	bool bTravelStarted = false;
};
