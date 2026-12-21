#include "NWSNetworkSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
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
	FFileHelper::SaveStringToFile(TEXT("HostLobby entered"), TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_StepA_HostLobby.txt"));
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
	FFileHelper::SaveStringToFile(TEXT("About to call CreateSession"), TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_StepB_CreateSession.txt"));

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
	FFileHelper::SaveStringToFile(TEXT("OnCreateSessionComplete success"), TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_Step0_OnSuccess.txt"));
	StartInternetHosting();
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
	if (IsInternetInvite(Target))
	{
		return StartRelayClient(Target, RequestingPC);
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
	StopRelay();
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

namespace
{
	bool ReadRelayInfo(const FString& Path, FString& OutStatus, FString& OutInvite, FString& OutDetail, int32& OutLocalPort)
	{
		FString Json;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			return false;
		}
		TSharedPtr<FJsonObject> Object;
		TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Object) || !Object.IsValid())
		{
			return false;
		}
		OutStatus = Object->GetStringField(TEXT("status"));
		OutInvite = Object->GetStringField(TEXT("invite"));
		OutDetail = Object->GetStringField(TEXT("detail"));
		Object->TryGetNumberField(TEXT("localPort"), OutLocalPort);
		return true;
	}
}

void UNWSNetworkSubsystem::Deinitialize()
{
	StopRelay();
	Super::Deinitialize();
}

FString UNWSNetworkSubsystem::MakeRelayPath(const TCHAR* FileName) const
{
	// Keep relay IPC inside the install's Saved folder. ProjectSavedDir can resolve to a
	// per-user location in Shipping, while packaged Development uses <ProjectDir>/Saved;
	// the game always has write access next to its own package and the helper can create it.
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved") / TEXT("NWSRelay") / FileName);
}

FString UNWSNetworkSubsystem::FindRelayExecutable() const
{
	FString Override;
	if (FParse::Value(FCommandLine::Get(), TEXT("NWSRelayExe="), Override))
	{
		Override.TrimStartAndEndInline();
		if (FPaths::FileExists(Override))
		{
			return FPaths::ConvertRelativePathToFull(Override);
		}
	}

	TArray<FString> Candidates;
	auto AddCandidate = [&Candidates](const FString& Dir)
	{
		if (!Dir.IsEmpty())
		{
			Candidates.Add(FPaths::ConvertRelativePathToFull(Dir / TEXT("NWSRelay.exe")));
		}
	};
	auto AddParents = [&AddCandidate](FString Dir, int32 MaxDepth)
	{
		FPaths::NormalizeFilename(Dir);
		while (Dir.EndsWith(TEXT("/")) || Dir.EndsWith(TEXT("\\")))
		{
			Dir.LeftChopInline(1);
		}
		for (int32 Depth = 0; Depth <= MaxDepth && !Dir.IsEmpty(); ++Depth)
		{
			AddCandidate(Dir);
			FString Parent = FPaths::GetPath(Dir);
			while (Parent.EndsWith(TEXT("/")) || Parent.EndsWith(TEXT("\\")))
			{
				Parent.LeftChopInline(1);
			}
			if (Parent.IsEmpty() || Parent.Equals(Dir, ESearchCase::IgnoreCase)) { break; }
			Dir = Parent;
		}
	};
	// In a Shipping build ProjectDir points at <install>/NWS while the exe lives deep
	// under NWS/Binaries/Win64. Check these and all parent directories of every root.
	AddParents(FPaths::ProjectDir(), 8);
	AddParents(FPaths::LaunchDir(), 8);
	FString AppName = FPlatformProcess::GetApplicationName(FPlatformProcess::GetCurrentProcessId());
	if (!AppName.IsEmpty())
	{
		AddParents(FPaths::GetPath(FPaths::ConvertRelativePathToFull(AppName)), 8);
	}

	for (const FString& Candidate : Candidates)
	{
		if (FPaths::FileExists(Candidate))
		{
			return Candidate;
		}
	}
	{
		FString Dump = TEXT("NWSRelay.exe lookup failed\n");
		Dump += TEXT("ProjectDir=") + FPaths::ProjectDir() + TEXT("\nLaunchDir=") + FPaths::LaunchDir() + TEXT("\nAppName=") + AppName + TEXT("\n");
		for (const FString& Candidate : Candidates) { Dump += Candidate + TEXT("\n"); }
		const FString DebugPath = MakeRelayPath(TEXT("relay_lookup.log"));
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(DebugPath), true);
		FFileHelper::SaveStringToFile(Dump, *DebugPath);
	}
	return FString();
}

bool UNWSNetworkSubsystem::IsInternetInvite(const FString& Address)
{
	return Address.TrimStartAndEnd().StartsWith(TEXT("NWS3-"), ESearchCase::IgnoreCase);
}

void UNWSNetworkSubsystem::StartInternetHosting()
{
	FFileHelper::SaveStringToFile(TEXT("StartInternetHosting enter"), TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_Step1_Enter.txt"));
	if (Relay.IsValid() && Relay->Mode == TEXT("host"))
	{
		return;
	}
	StopRelay();

	const FString Exe = FindRelayExecutable();
	FFileHelper::SaveStringToFile(Exe.IsEmpty() ? FString(TEXT("Exe MISSING")) : Exe, TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_Step3_Exe.txt"));
	auto RelayDebug = [this](const FString& Line)
	{
		const FString DebugPath = MakeRelayPath(TEXT("relay_launch.log"));
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(DebugPath), true);
		FFileHelper::SaveStringToFile(Line + LINE_TERMINATOR, *DebugPath);
	};
	if (Exe.IsEmpty())
	{
		RelayDebug(TEXT("Host relay launch aborted: NWSRelay executable was not found."));
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: NWSRelay.exe not found; Internet invite is unavailable. LAN still works."));
		return;
	}

	const FString InfoPath = MakeRelayPath(TEXT("host_relay.json"));
	const FString StopPath = InfoPath + TEXT(".stop");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(InfoPath), true);
	IFileManager::Get().Delete(*InfoPath, false, true, true);
	IFileManager::Get().Delete(*StopPath, false, true, true);

	FString Args = FString::Printf(TEXT("host --game-port 7777 --info \"%s\" --stop \"%s\" --parent-pid %u"),
		*InfoPath, *StopPath, FPlatformProcess::GetCurrentProcessId());
	RelayDebug(FString::Printf(TEXT("Host relay launch: exe='%s' args='%s'"), *Exe, *Args));
	uint32 ProcessId = 0;
	FFileHelper::SaveStringToFile(Args, TEXT("C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_Step4_Args.txt"));
	FProcHandle Process = FPlatformProcess::CreateProc(*Exe, *Args, true, true, true, &ProcessId, 0, *FPaths::GetPath(Exe), nullptr, nullptr);
	if (!Process.IsValid())
	{
		RelayDebug(TEXT("Host relay CreateProc returned invalid handle."));
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Could not launch NWSRelay.exe for Internet hosting (LAN still works)."));
		return;
	}
	RelayDebug(FString::Printf(TEXT("Host relay CreateProc ok pid=%u valid=%d"), ProcessId, Process.IsValid() ? 1 : 0));

	TSharedPtr<FNWSNetworkRelayState> NewState = MakeShared<FNWSNetworkRelayState>();
	NewState->Mode = TEXT("host");
	NewState->InfoPath = InfoPath;
	NewState->StopPath = StopPath;
	NewState->Status = TEXT("starting");
	NewState->Detail = TEXT("Готовлю интернет-приглашение...");
	NewState->StartedAt = FPlatformTime::Seconds();
	NewState->Process = Process;
	Relay = NewState;
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Internet relay started (host pid=%u, exe=%s)."), ProcessId, *Exe);
}

bool UNWSNetworkSubsystem::StartRelayClient(const FString& Invite, APlayerController* RequestingPC)
{
	if (!RequestingPC)
	{
		return false;
	}
	StopRelay();

	const FString Exe = FindRelayExecutable();
	if (Exe.IsEmpty())
	{
		LastError = TEXT("Для интернет-игры не найден NWSRelay.exe рядом с игрой. Переустановите сборку.");
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		return false;
	}
	const FString InfoPath = MakeRelayPath(TEXT("guest_relay.json"));
	const FString StopPath = InfoPath + TEXT(".stop");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(InfoPath), true);
	IFileManager::Get().Delete(*InfoPath, false, true, true);
	IFileManager::Get().Delete(*StopPath, false, true, true);

	const FString CleanInvite = Invite.TrimStartAndEnd();
	FString Args = FString::Printf(TEXT("connect --invite \"%s\" --info \"%s\" --stop \"%s\" --parent-pid %u"),
		*CleanInvite, *InfoPath, *StopPath, FPlatformProcess::GetCurrentProcessId());
	uint32 ProcessId = 0;
	FProcHandle Process = FPlatformProcess::CreateProc(*Exe, *Args, true, true, true, &ProcessId, 0, *FPaths::GetPath(Exe), nullptr, nullptr);
	if (!Process.IsValid())
	{
		LastError = TEXT("Не удалось запустить интернет-мост NWSRelay.exe. Попробуйте перезапустить игру.");
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		return false;
	}

	TSharedPtr<FNWSNetworkRelayState> NewState = MakeShared<FNWSNetworkRelayState>();
	NewState->Mode = TEXT("connect");
	NewState->InfoPath = InfoPath;
	NewState->StopPath = StopPath;
	NewState->Invite = CleanInvite;
	NewState->Status = TEXT("starting");
	NewState->Detail = TEXT("Связываемся с хостом через интернет...");
	NewState->StartedAt = FPlatformTime::Seconds();
	NewState->Process = Process;
	NewState->RequestingPC = RequestingPC;
	Relay = NewState;
	LastError = TEXT("Интернет-приглашение: связываемся с хостом...");
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Internet relay client started (pid=%u, invite=%s)."), ProcessId, *CleanInvite);
	return true;
}

void UNWSNetworkSubsystem::StopRelay()
{
	if (!Relay.IsValid())
	{
		return;
	}
	if (!Relay->StopPath.IsEmpty())
	{
		FFileHelper::SaveStringToFile(FString(TEXT("stop")), *Relay->StopPath);
	}
	if (Relay->Process.IsValid())
	{
		FPlatformProcess::TerminateProc(Relay->Process, true);
		FPlatformProcess::CloseProc(Relay->Process);
	}
	if (!Relay->InfoPath.IsEmpty())
	{
		IFileManager::Get().Delete(*Relay->InfoPath, false, true, true);
	}
	if (!Relay->StopPath.IsEmpty())
	{
		IFileManager::Get().Delete(*Relay->StopPath, false, true, true);
	}
	Relay.Reset();
}

void UNWSNetworkSubsystem::PollRelay()
{
	if (!Relay.IsValid())
	{
		return;
	}

	FString Status, Invite, Detail;
	int32 LocalPort = 0;
	if (ReadRelayInfo(Relay->InfoPath, Status, Invite, Detail, LocalPort))
	{
		Relay->Status = Status;
		Relay->Detail = Detail;
		if (!Invite.IsEmpty()) { Relay->Invite = Invite; }
		if (LocalPort > 0) { Relay->LocalPort = LocalPort; }
		Relay->bReady = Status == TEXT("ready");

		if (Relay->Mode == TEXT("connect"))
		{
			if (Status == TEXT("ready") && Relay->LocalPort > 0 && !Relay->bOpenSent)
			{
				if (APlayerController* PC = Relay->RequestingPC.Get())
				{
					PC->ConsoleCommand(FString::Printf(TEXT("open 127.0.0.1:%d"), Relay->LocalPort));
					Relay->bOpenSent = true;
					LastError = TEXT("Прямое интернет-соединение установлено. Заходим в лобби...");
					UE_LOG(LogNWS, Log, TEXT("NWS NET: Internet relay ready; opening 127.0.0.1:%d."), Relay->LocalPort);
				}
			}
			else if (Status == TEXT("failed"))
			{
				LastError = Detail.IsEmpty() ? FString(TEXT("Не удалось подключиться к интернет-лобби.")) : Detail;
				UE_LOG(LogNWS, Warning, TEXT("NWS NET: Internet relay failed: %s"), *LastError);
				StopRelay();
				return;
			}
			else if (!Relay->bOpenSent && !Detail.IsEmpty())
			{
				LastError = Detail;
			}
		}
	}

	if (!Relay.IsValid())
	{
		return;
	}
	if (Relay->Mode == TEXT("connect") && !Relay->bOpenSent && FPlatformTime::Seconds() - Relay->StartedAt > 50.0)
	{
		LastError = TEXT("Интернет-мост не ответил за 50 секунд. Попробуйте создать лобби заново.");
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		StopRelay();
		return;
	}
	if (!FPlatformProcess::IsProcRunning(Relay->Process))
	{
		if (Relay->Mode == TEXT("connect") && !Relay->bOpenSent)
		{
			LastError = TEXT("Интернет-мост завершил работу до подключения. Проверьте, что сборка распакована полностью.");
			UE_LOG(LogNWS, Warning, TEXT("NWS NET: %s"), *LastError);
		}
		FPlatformProcess::CloseProc(Relay->Process);
		Relay.Reset();
	}
}

const FString& UNWSNetworkSubsystem::GetInternetInvite() const
{
	static const FString Empty;
	if (!Relay.IsValid() || Relay->Mode != TEXT("host"))
	{
		return Empty;
	}
	return Relay->Invite;
}

bool UNWSNetworkSubsystem::IsInternetInviteReady() const
{
	return Relay.IsValid() && Relay->Mode == TEXT("host") && Relay->bReady && !Relay->Invite.IsEmpty();
}

FString UNWSNetworkSubsystem::GetInternetStatusText() const
{
	if (!Relay.IsValid() || Relay->Mode != TEXT("host"))
	{
		return FString();
	}
	if (Relay->Status == TEXT("ready"))
	{
		return TEXT("Код готов. Друг открывает «Мультиплеер → Подключиться по коду» и вставляет его.\nЕсли Windows спросит про брандмауэр для NWSRelay.exe — нажмите «Разрешить».");
	}
	if (Relay->Status == TEXT("failed"))
	{
		return Relay->Detail.IsEmpty() ? FString(TEXT("Интернет-приглашение недоступно. Локальная сеть продолжает работать.")) : Relay->Detail;
	}
	return Relay->Detail.IsEmpty() ? FString(TEXT("Готовлю интернет-приглашение...")) : Relay->Detail;
}
