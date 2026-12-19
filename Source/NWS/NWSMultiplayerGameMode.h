#pragma once

#include "CoreMinimal.h"
#include "NWSGameMode.h"
#include "TimerManager.h"
#include "NWSMultiplayerGameMode.generated.h"

/**
 * Server-authoritative multiplayer gameplay mode. Waits for all expected lobby
 * players to reconnect after travel, then picks one random killer and spawns
 * role-specific characters. A local arena copy is built by every player's
 * controller because the prototype arena is spawned at runtime.
 */
UCLASS()
class NWS_API ANWSMultiplayerGameMode : public ANWSGameMode
{
	GENERATED_BODY()

public:
	ANWSMultiplayerGameMode();

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	/** Ends the match for every client by updating replicated GameState. */
	void EndMatch(const FString& WinnerTeam, const FString& Reason);
	/** Development helper: make an active police countdown expire on the next Tick. */
	void DebugExpirePoliceTimer();

private:
	void CheckReadyToAssign();
	void StartMatchSetup();
	void SpawnObjectiveActors();
	bool FindGroundSpot(const FVector2D& Point, FVector& OutLocation) const;
	FTransform GetPlayerSpawnTransform(int32 PlayerIndex) const;

	FTimerHandle ReadinessTimerHandle;
	bool bRolesAssigned = false;
	int32 ExpectedPlayers = 2;
	double MatchLoadTime = 0.0;
	double LastWaitingLogTime = 0.0;
	double PoliceEndTime = 0.0;
	bool bPoliceTimerStarted = false;
	bool bMatchEnded = false;
};
