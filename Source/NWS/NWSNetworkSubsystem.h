#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NWSNetworkSubsystem.generated.h"

class APlayerController;

/** State of the out-of-process Internet bridge (NWSRelay.exe).
 *  Host mode: NAT hole-punch host, invite code in Invite.
 *  Connect mode: joins an invite, then opens 127.0.0.1:LocalPort for Unreal.
 */
struct FNWSNetworkRelayState
{
	FString Mode;
	FString InfoPath;
	FString StopPath;
	FString Invite;
	FString Status;
	FString Detail;
	int32 LocalPort = 0;
	bool bReady = false;
	bool bOpenSent = false;
	double StartedAt = 0.0;
	FProcHandle Process;
	TWeakObjectPtr<APlayerController> RequestingPC;
};

/** One lobby as seen by the browser. */
struct FNWSLobbyListEntry
{
	FString LobbyName;
	FString HostName;
	FString Address;
	int32 MaxPlayers = 2;
};

/**
 * Session/lobby transport built on UE's online session interface configured with
 * OnlineSubsystemNull (LAN beacon discovery + direct IP connections).
 */
UCLASS()
class NWS_API UNWSNetworkSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool HostLobby(const FString& LobbyName, int32 MaxPlayers, const FString& HostName);
	void FindLobbies();
	bool JoinLobby(int32 EntryIndex, APlayerController* RequestingPC);
	bool ConnectDirect(const FString& Address, APlayerController* RequestingPC);
	void CancelSearch();
	void TravelToGameplay(int32 PlayerCount);
	void EndHostedSession();
	void DestroyLocalSession();
	virtual void Deinitialize() override;

	/** True when Address is an Internet invite code (NWS3-...). */
	static bool IsInternetInvite(const FString& Address);

	/** Host relay controls. StartInternetHosting is called automatically for a new LAN-backed lobby. */
	void StartInternetHosting();
	void StopRelay();
	void PollRelay();
	const FString& GetInternetInvite() const;
	bool IsInternetInviteReady() const;
	FString GetInternetStatusText() const;
	bool IsRelayActive() const { return Relay.IsValid(); }

	bool IsSearchInProgress() const { return bSearchInProgress; }
	bool IsHostingLobby() const { return bHosting; }
	bool IsJoiningLobby() const { return bJoinInProgress; }
	const TArray<FNWSLobbyListEntry>& GetLobbyEntries() const { return Entries; }
	const FString& GetLastError() const { return LastError; }

	const FString& GetPendingLobbyName() const { return PendingLobbyName; }
	int32 GetPendingMaxPlayers() const { return PendingMaxPlayers; }
	const FString& GetPendingHostName() const { return PendingHostName; }
	int32 GetExpectedPlayers() const { return ExpectedPlayers; }
	void SetExpectedPlayers(int32 InExpectedPlayers) { ExpectedPlayers = InExpectedPlayers; }

private:
	void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void OnFindSessionsComplete(bool bWasSuccessful);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	bool StartRelayClient(const FString& Invite, APlayerController* RequestingPC);
	FString FindRelayExecutable() const;
	FString MakeRelayPath(const TCHAR* FileName) const;

	FString PendingLobbyName;
	FString PendingHostName;
	FString LastError;
	int32 PendingMaxPlayers = 2;
	int32 ExpectedPlayers = 0;

	TSharedPtr<FOnlineSessionSearch> ActiveSearch;
	TArray<FOnlineSessionSearchResult> FoundSessions;
	TArray<FNWSLobbyListEntry> Entries;

	FDelegateHandle CreateCompleteHandle;
	FDelegateHandle FindCompleteHandle;
	FDelegateHandle JoinCompleteHandle;

	TWeakObjectPtr<APlayerController> PendingJoinPC;
	bool bSearchInProgress = false;
	bool bHosting = false;
	bool bCreateInProgress = false;
	bool bJoinInProgress = false;

	TSharedPtr<FNWSNetworkRelayState> Relay;
};
