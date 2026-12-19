#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NWSGameMode.generated.h"

/**
 * Game mode for both maps. The menu map has no pawn; the player character is spawned by
 * ANWSPlayerController after L_Gameplay loads. BuildArena() creates a small night
 * arena at runtime so the project has no dependency on hand-placed level assets.
 */
UCLASS()
class NWS_API ANWSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANWSGameMode();

	/** Spawns the prototype arena once. Safe to call multiple times. */
	void BuildArena();

	/**
	 * Deterministic arena builder callable on clients too: runtime-spawned
	 * geometry does not replicate, so every machine builds its own local copy
	 * of the nighttime arena. Gameplay actors are spawned separately.
	 */
	static void BuildArenaInWorld(UWorld* World);

private:
	bool bArenaBuilt = false;
};
