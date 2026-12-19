#include "NWSLobbyGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NWS.h"
#include "NWSMultiplayerGameState.h"
#include "NWSPlayerController.h"
#include "NWSPlayerState.h"
#include "NWSNetworkSubsystem.h"

ANWSLobbyGameMode::ANWSLobbyGameMode()
{
	PlayerControllerClass = ANWSPlayerController::StaticClass();
	PlayerStateClass = ANWSPlayerState::StaticClass();
	GameStateClass = ANWSMultiplayerGameState::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	bStartPlayersAsSpectators = true;
}

void ANWSLobbyGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	UNWSNetworkSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNWSNetworkSubsystem>() : nullptr;
	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (State)
	{
		State->LobbyName = (Net && !Net->GetPendingLobbyName().IsEmpty())
			? Net->GetPendingLobbyName()
			: FString(TEXT("\u041B\u041E\u0411\u0411\u0418"));
		State->MaxPlayers = Net ? Net->GetPendingMaxPlayers() : 2;
		State->bCountdownActive = false;
		State->CountdownSeconds = 0;
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby game mode started (name='%s', max=%d)."),
			*State->LobbyName, State->MaxPlayers);
	}
}

void ANWSLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (!HasAuthority() || !NewPlayer)
	{
		return;
	}

	ANWSPlayerState* PlayerState = NewPlayer->GetPlayerState<ANWSPlayerState>();
	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!State)
	{
		return;
	}

	if (PlayerState && (NewPlayer->GetNetConnection() == nullptr || NewPlayer->IsLocalController()))
	{
		PlayerState->bIsHost = true;
	}

	const int32 PlayerCount = State->PlayerArray.Num();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby login %s (players=%d/%d)."),
		PlayerState ? *PlayerState->GetPlayerName() : TEXT("?"), PlayerCount, State->MaxPlayers);

	if (PlayerCount > State->MaxPlayers || State->bCountdownActive)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Refusing late/full lobby login."));
		NewPlayer->ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("\u041B\u041E\u0411\u0411\u0418 \u041D\u0415\u0414\u041E\u0421\u0422\u0423\u041F\u041D\u041E")));
		NewPlayer->Destroy();
	}
}

void ANWSLobbyGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// The lobby has no pawns. Overriding this avoids engine FindPlayerStart
	// warnings for every login; gameplay characters are spawned after travel.
}

void ANWSLobbyGameMode::Logout(AController* Exiting)
{
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby player left."));
	Super::Logout(Exiting);
}

void ANWSLobbyGameMode::TryStartMatch(APlayerController* RequestingPlayer)
{
	if (!HasAuthority() || bCountdownRunning || bTravelStarted || !RequestingPlayer)
	{
		return;
	}

	ANWSPlayerState* RequesterState = RequestingPlayer->GetPlayerState<ANWSPlayerState>();
	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!RequesterState || !RequesterState->bIsHost)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Only the host can start the match."));
		return;
	}
	if (!State)
	{
		return;
	}

	const int32 PlayerCount = State->PlayerArray.Num();
	if (PlayerCount < 2)
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Start refused \u2014 at least two players are required."));
		return;
	}
	if (PlayerCount > State->MaxPlayers)
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Start refused \u2014 the lobby is over its player limit."));
		return;
	}

	bCountdownRunning = true;
	State->bCountdownActive = true;
	State->CountdownSeconds = 5;
	CountdownEndTime = GetWorld()->GetTimeSeconds() + 5.0;
	GetWorld()->GetTimerManager().SetTimer(
		CountdownTimerHandle, FTimerDelegate::CreateUObject(this, &ANWSLobbyGameMode::TickCountdown), 0.2f, true, 0.f);

	if (UNWSNetworkSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNWSNetworkSubsystem>() : nullptr)
	{
		Net->EndHostedSession();
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Host started the match. Countdown 5 seconds, players=%d."), PlayerCount);
}

void ANWSLobbyGameMode::TickCountdown()
{
	if (!bCountdownRunning || bTravelStarted)
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!State || !GetWorld())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Remaining = FMath::Max(0, FMath::CeilToInt(CountdownEndTime - Now));
	if (Remaining != State->CountdownSeconds)
	{
		State->CountdownSeconds = Remaining;
	}

	if (Now >= CountdownEndTime)
	{
		bCountdownRunning = false;
		bTravelStarted = true;
		GetWorld()->GetTimerManager().ClearTimer(CountdownTimerHandle);
		const int32 PlayerCount = State->PlayerArray.Num();
		State->CountdownSeconds = 0;
		State->bCountdownActive = false;
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby countdown finished. Travelling with %d player(s)."), PlayerCount);

		if (UNWSNetworkSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNWSNetworkSubsystem>() : nullptr)
		{
			Net->TravelToGameplay(PlayerCount);
		}
	}
}
