#include "NWSNetworkSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NWS.h"
#include "Online.h"
#include "Online/OnlineSessionNames.h"

namespace
{
	const FName LobbyNameSetting(TEXT("NWSLobbyName"));
	const FName HostNameSetting(TEXT("NWSHostName"));
	const FName ProtocolSetting(TEXT("NWSProto"));
	constexpr int32 NWSProtocolVersion = 1;
}

bool UNWSNetworkSubsystem::HostLobby(const FString& LobbyName, int32 MaxPlayers, const FString& HostName)
{
	if (bHosting || bCreateInProgress)
	{
		LastError = TEXT("Already hosting a lobby.");
		return false;
	}

	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (!Session.IsValid())
	{
		LastError = TEXT("Online session interface is unavailable (OnlineSubsystemNull).");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return false;
	}

	PendingLobbyName = LobbyName.TrimStartAndEnd().Left(32);
	PendingHostName = HostName.TrimStartAndEnd().Left(24);
	PendingMaxPlayers = FMath::Clamp(MaxPlayers, 2, 8);
	ExpectedPlayers = 0;
	LastError.Reset();

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = PendingMaxPlayers;
	Settings.NumPrivateConnections = 0;
	Settings.bIsLANMatch = true;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = false;
	Settings.bAllowInvites = false;
	Settings.bUseLobbiesIfAvailable = false;
	Settings.bUsesPresence = false;
	Settings.bAllowJoinViaPresence = true;
	Settings.bAllowJoinViaPresenceFriendsOnly = false;
	Settings.Set(LobbyNameSetting, PendingLobbyName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(HostNameSetting, PendingHostName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(ProtocolSetting, NWSProtocolVersion, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	CreateCompleteHandle = Session->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UNWSNetworkSubsystem::OnCreateSessionComplete));
	bCreateInProgress = true;

	if (!Session->CreateSession(0, NAME_GameSession, Settings))
	{
		Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
		CreateCompleteHandle.Reset();
		bCreateInProgress = false;
		LastError = TEXT("CreateSession failed to start.");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return false;
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Creating LAN lobby '%s' (max=%d, host=%s)."),
		*PendingLobbyName, PendingMaxPlayers, *PendingHostName);
	return true;
}

void UNWSNetworkSubsystem::OnCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid())
	{
		Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
	}
	CreateCompleteHandle.Reset();
	bCreateInProgress = false;

	if (!bWasSuccessful)
	{
		LastError = TEXT("The host session could not be created.");
		bHosting = false;
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	bHosting = true;
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Host session created. Opening listen-server lobby map."));

	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		LastError = TEXT("No world available to start the lobby.");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	World->ServerTravel(TEXT("/Game/NWS/Maps/L_MainMenu?listen?game=/Script/NWS.NWSLobbyGameMode"), true);
}

void UNWSNetworkSubsystem::FindLobbies()
{
	if (bSearchInProgress)
	{
		return;
	}

	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (!Session.IsValid())
	{
		LastError = TEXT("Online session interface is unavailable (OnlineSubsystemNull).");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	ActiveSearch = MakeShared<FOnlineSessionSearch>();
	ActiveSearch->bIsLanQuery = true;
	ActiveSearch->MaxSearchResults = 32;
	ActiveSearch->PingBucketSize = 50;
	ActiveSearch->TimeoutInSeconds = 4.0f;
	Entries.Reset();
	FoundSessions.Reset();
	LastError.Reset();

	FindCompleteHandle = Session->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UNWSNetworkSubsystem::OnFindSessionsComplete));
	bSearchInProgress = true;

	UE_LOG(LogNWS, Log, TEXT("NWS NET: LAN lobby search started."));
	if (!Session->FindSessions(0, ActiveSearch.ToSharedRef()))
	{
		Session->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
		FindCompleteHandle.Reset();
		bSearchInProgress = false;
		LastError = TEXT("FindSessions failed to start.");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
	}
}

void UNWSNetworkSubsystem::OnFindSessionsComplete(bool bWasSuccessful)
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid())
	{
		Session->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
	}
	FindCompleteHandle.Reset();
	bSearchInProgress = false;

	Entries.Reset();
	FoundSessions.Reset();

	if (!bWasSuccessful || !ActiveSearch.IsValid())
	{
		LastError = TEXT("LAN search failed.");
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	for (const FOnlineSessionSearchResult& Result : ActiveSearch->SearchResults)
	{
		int32 Protocol = 0;
		if (!Result.Session.SessionSettings.Get(ProtocolSetting, Protocol) || Protocol != NWSProtocolVersion)
		{
			continue;
		}

		FNWSLobbyListEntry Entry;
		Entry.LobbyName = TEXT("\u041B\u041E\u0411\u0411\u0418");
		Result.Session.SessionSettings.Get(LobbyNameSetting, Entry.LobbyName);
		Entry.HostName = Result.Session.OwningUserName;
		Result.Session.SessionSettings.Get(HostNameSetting, Entry.HostName);
		Entry.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		if (Session.IsValid())
		{
			Session->GetResolvedConnectString(Result, NAME_GamePort, Entry.Address);
		}

		Entries.Add(MoveTemp(Entry));
		FoundSessions.Add(Result);
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Found lobby '%s' host='%s' max=%d address='%s'."),
			*Entries.Last().LobbyName, *Entries.Last().HostName, Entries.Last().MaxPlayers, *Entries.Last().Address);
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: LAN search complete, %d NWS lobby(s)."), Entries.Num());
}

bool UNWSNetworkSubsystem::JoinLobby(int32 EntryIndex, APlayerController* RequestingPC)
{
	if (bJoinInProgress || !RequestingPC || !FoundSessions.IsValidIndex(EntryIndex))
	{
		return false;
	}

	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (!Session.IsValid())
	{
		LastError = TEXT("Online session interface is unavailable.");
		return false;
	}

	PendingJoinPC = RequestingPC;
	JoinCompleteHandle = Session->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UNWSNetworkSubsystem::OnJoinSessionComplete));
	bJoinInProgress = true;
	LastError.Reset();
	const FString EntryName = Entries.IsValidIndex(EntryIndex) ? Entries[EntryIndex].LobbyName : FString(TEXT("?"));
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Joining lobby entry %d (%s)."), EntryIndex, *EntryName);

	if (!Session->JoinSession(0, NAME_GameSession, FoundSessions[EntryIndex]))
	{
		Session->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
		JoinCompleteHandle.Reset();
		bJoinInProgress = false;
		PendingJoinPC.Reset();
		LastError = TEXT("JoinSession failed to start.");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return false;
	}
	return true;
}

void UNWSNetworkSubsystem::OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid())
	{
		Session->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
	}
	JoinCompleteHandle.Reset();
	bJoinInProgress = false;

	APlayerController* PC = PendingJoinPC.Get();
	PendingJoinPC.Reset();
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		LastError = FString::Printf(TEXT("JoinSession failed (result=%d)."), static_cast<int32>(Result));
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	FString ConnectInfo;
	if (!Session.IsValid() || !Session->GetResolvedConnectString(NAME_GameSession, ConnectInfo))
	{
		LastError = TEXT("Could not resolve the lobby address.");
		UE_LOG(LogNWS, Error, TEXT("NWS NET: %s"), *LastError);
		return;
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Joined session, travelling to %s."), *ConnectInfo);
	if (PC)
	{
		PC->ClientTravel(ConnectInfo, ETravelType::TRAVEL_Absolute);
	}
}

bool UNWSNetworkSubsystem::ConnectDirect(const FString& Address, APlayerController* RequestingPC)
{
	if (!RequestingPC)
	{
		return false;
	}

	FString Target = Address.TrimStartAndEnd();
	if (Target.IsEmpty())
	{
		return false;
	}
	if (!Target.Contains(TEXT(":")))
	{
		Target += TEXT(":7777");
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Direct connect to %s."), *Target);
	RequestingPC->ConsoleCommand(FString::Printf(TEXT("open %s"), *Target));
	return true;
}

void UNWSNetworkSubsystem::CancelSearch()
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid())
	{
		if (bSearchInProgress)
		{
			Session->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
			Session->CancelFindSessions();
		}
		FindCompleteHandle.Reset();
	}
	bSearchInProgress = false;
}

void UNWSNetworkSubsystem::EndHostedSession()
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid() && Session->GetNamedSession(NAME_GameSession))
	{
		Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
		CreateCompleteHandle.Reset();
		Session->DestroySession(NAME_GameSession);
	}
	bHosting = false;
}

void UNWSNetworkSubsystem::DestroyLocalSession()
{
	IOnlineSessionPtr Session = Online::GetSessionInterface();
	if (Session.IsValid() && Session->GetNamedSession(NAME_GameSession))
	{
		Session->DestroySession(NAME_GameSession);
	}
	if (Session.IsValid())
	{
		Session->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
		Session->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
	}
	JoinCompleteHandle.Reset();
	CreateCompleteHandle.Reset();
	PendingJoinPC.Reset();
	bJoinInProgress = false;
	bHosting = false;
	bCreateInProgress = false;
}

void UNWSNetworkSubsystem::TravelToGameplay(int32 PlayerCount)
{
	ExpectedPlayers = FMath::Max(PlayerCount, 2);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Travel to multiplayer gameplay, expected players=%d."), ExpectedPlayers);

	// The lobby is over: stop advertising it and release the host session before travel.
	EndHostedSession();

	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (World)
	{
		World->ServerTravel(TEXT("/Game/NWS/Maps/L_Gameplay?listen?game=/Script/NWS.NWSMultiplayerGameMode"), true);
	}
	else
	{
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Cannot travel to multiplayer gameplay: no world."));
	}
}
