#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NWSStoryGameMode.generated.h"

/** Tiny game mode used only by the separate story scene. */
UCLASS()
class NWS_API ANWSStoryGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANWSStoryGameMode();
};
