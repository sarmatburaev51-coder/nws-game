#include "NWSStoryGameMode.h"

#include "NWSStoryPlayerController.h"

ANWSStoryGameMode::ANWSStoryGameMode()
{
	PlayerControllerClass = ANWSStoryPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	bStartPlayersAsSpectators = false;
}
