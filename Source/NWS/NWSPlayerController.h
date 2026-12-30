#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SNWSGameHud.h"
#include "SNWSEmoteWheel.h"
#include "SNWSLobbyBrowser.h"
#include "SNWSLobbyRoom.h"
#include "SNWSMatchHud.h"
#include "SNWSMatchResult.h"
#include "SNWSPlaySetupPanel.h"
#include "SNWSReactionMinigame.h"
#include "SNWSRoleReveal.h"
#include "SNWSMainMenu.h"
#include "SNWSStoryChapters.h"
#include "SNWSPauseMenu.h"
#include "SNWSProfilePanel.h"
#include "NWSPlayerController.generated.h"

class UAudioComponent;
class ACameraActor;
class ANWSCharacter;
class ANWSPartPickup;
class UNWSProfileSave;
class UNWSNetworkSubsystem;
class USoundBase;
class UTexture2D;
class SNWSStoryIntro;

/**
 * Shows the code-built main menu on L_MainMenu, manages the local profile and
 * GameJolt link, then starts gameplay on L_Gameplay as the selected role.
 */
UCLASS()
class NWS_API ANWSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANWSPlayerController();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server-authoritative multiplayer requests. */
	UFUNCTION(Server, Reliable)
	void ServerRequestStartMatch();

	UFUNCTION(Server, Reliable)
	void ServerAnnounceProfile(const FString& Nickname);

	UFUNCTION(Client, Reliable)
	void ClientBeginRoleReveal(const FString& RoleId);

	UFUNCTION(Server, Reliable)
	void ServerLeaveLobby();

	/** Gameplay interactions validated on the server. */
	UFUNCTION(Server, Reliable)
	void ServerCollectPart(ANWSPartPickup* Part);

	UFUNCTION(Server, Reliable)
	void ServerLoadPart();

	UFUNCTION(Server, Reliable)
	void ServerPanelReactionSucceeded();

	UFUNCTION(Server, Reliable)
	void ServerCallPolice();

	/** Development-only helpers, bound only when the game is launched with -NWSDev. */
	UFUNCTION(Server, Reliable)
	void ServerDebugGiveAllParts();

	UFUNCTION(Server, Reliable)
	void ServerDebugRepairPanel();

	UFUNCTION(Server, Reliable)
	void ServerDebugCallPolice();

	UFUNCTION(Server, Reliable)
	void ServerDebugDamageSurvivors();

	UFUNCTION(Server, Reliable)
	void ServerDebugTeleportSelf(FVector Location);

	UFUNCTION(Server, Reliable)
	void ServerDebugFinishPoliceTimer();

protected:
	virtual void BeginPlay() override;

private:
	void LoadProfile();
	void SaveProfile();

	void ShowMainMenu();
	void HideMainMenu();
	void StartMenuMusic();
	void StopMenuMusic();
	void PlayUiHoverSound();
	void PlayUiClickSound();

	void HandlePlay();
	void HandleStory();
	void HandleCloseStoryChapters();
	void CloseStoryChaptersPanel();
	void HandleStoryChapterSelected(int32 ChapterIndex);
	void TickStoryChapterTransition(float DeltaSeconds);
	void UpdateStoryIntro(float DeltaSeconds);
	void FinishStoryIntro();
	void PlayStoryTypeSound();
	void HandleProfile();
	void HandleExit();
	void HandleEmotePressed();
	void HandleEmoteSelected(const FString& EmoteId);
	void HandleEmoteCancelled();
	void CloseEmoteWheelUi();

	void HandleMultiplayer();
	void CloseLobbyBrowser();
	void HandleLobbyBack();
	void HandleLobbyRefresh();
	void HandleLobbyCreate(const FString& LobbyName, int32 MaxPlayers);
	void HandleLobbyJoin(int32 EntryIndex);
	void HandleLobbyDirectConnect(const FString& Address);
	void HandleHostStartPressed();
	void HandleLeaveLobbyPressed();
	void HandleCopyInviteCode();
	void ShowLobbyRoom();
	void UpdateLobbyBrowserUi();
	void UpdateLobbyRoomUi();
	void ShowRoleReveal(const FString& RoleId);
	void HandleRoleRevealComplete();
	UNWSNetworkSubsystem* GetNetworkSubsystem() const;
	void AnnounceProfileToServer();

	void HandleInteractPressed();
	void HandleInteractReleased();
	void TickMultiplayerMatch(float DeltaSeconds);
	void OpenReactionMinigame();
	void CloseReactionMinigame();
	void HandleReactionSuccess();
	void HandleReactionFail();
	void HandleReactionCancel();
	void BeginSpectating();
	void UpdateSpectatorTarget(bool bForceFirst);
	void SpectateNext();
	void SpectatePrevious();
	void SwitchSpectator(int32 Direction);
	void ShowMultiplayerHud();
	void HideMultiplayerHud();
	void ShowMultiplayerResult();
	void HandleResultLeaveToMenu();

	void DebugTeleportToPart();
	void DebugTeleportToPanel();
	void DebugGiveAllParts();
	void DebugRepairPanel();
	void DebugCallPolice();
	void DebugDamageSurvivors();
	void DebugTeleportToEnemy();
	void DebugAimAtEnemy();
	void DebugTeleportKillerToLight();
	void DebugFinishPoliceTimer();
	void DebugTeleportLocal(ANWSCharacter* LocalCharacter, const FVector& Location);

	void TogglePauseMenu();
	void ShowPauseMenu();
	void ClosePauseMenuUi(bool bUnpauseGame, bool bShowHudAfter);
	void HandleResumeGame();
	void HandleRestartGame();
	void HandleReturnToMenu();
	void HandleExitFromPause();
	void HandleClosePlaySetup();
	void ClosePlaySetupPanel();
	void StartGameWithSelection(const FString& RoleId, const FString& CharacterId);
	void HandleCloseProfile();
	void HandleSaveProfile(const FString& NewNickname, const FLinearColor& NewColor);
	void HandleGameJoltLogin(const FString& Username, const FString& GameToken);
	void HandleGameJoltLogout();
	void HandleRedeemPromoCode(const FString& Code);
	void HandleOpenGameJoltRegistration();
	void HandleOpenGameJoltSite();
	void SendGameJoltHttpRequest(const FString& Url, int32 RequestSerial, bool bUserLookup);
	void HandleGameJoltResponse(
		const FString& ResponseBody, int32 ResponseCode, bool bRequestSucceeded,
		int32 RequestSerial, bool bUserLookup);

	void CloseProfilePanel();
	void ShowGameHud();
	void HideGameHud();
	FString GetSelectedRoleId() const;
	FString GetSelectedCharacterId() const;
	void EnterGameplay();
	void SpawnSurvivor();
	void UpdateMenuProfileDisplay();
	void UpdateGameJoltUi();
	FString GetGameJoltAccountLabel() const;
	FString BuildGameJoltApiUrl(
		const FString& Endpoint, const TArray<TPair<FString, FString>>& InParams) const;
	FTransform GetSurvivorStartTransform() const;

	UPROPERTY(Transient)
	TObjectPtr<UNWSProfileSave> Profile;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> MenuMusicSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> UiHoverSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> UiClickSound;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MenuMusicComponent;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BackdropMainTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BackdropCleanTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> KillerCardTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> EmoteWheelTexture;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> StoryTypeSounds;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> StoryVhsSound;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StoryVhsAudioComponent;

	TSharedPtr<SNWSMainMenu> MenuWidget;
	TSharedPtr<SNWSStoryChapters> StoryChaptersWidget;
	TSharedPtr<SNWSStoryIntro> StoryIntroWidget;
	TSharedPtr<SNWSProfilePanel> ProfileWidget;
	TSharedPtr<SNWSPlaySetupPanel> PlaySetupWidget;
	TSharedPtr<SNWSPauseMenu> PauseMenuWidget;
	TSharedPtr<SNWSGameHud> GameHudWidget;
	TSharedPtr<SNWSEmoteWheel> EmoteWheelWidget;
	TSharedPtr<SNWSLobbyBrowser> LobbyBrowserWidget;
	TSharedPtr<SNWSLobbyRoom> LobbyRoomWidget;
	TSharedPtr<SNWSRoleReveal> RoleRevealWidget;
	TSharedPtr<SNWSMatchHud> MatchHudWidget;
	TSharedPtr<SNWSReactionMinigame> ReactionWidget;
	TSharedPtr<SNWSMatchResult> MatchResultWidget;
	TWeakObjectPtr<ANWSCharacter> SpectateTarget;
	TWeakObjectPtr<ACameraActor> SpectatorCamera;

	bool bPlayRequested = false;
	bool bStoryIntroActive = false;
	bool bStoryVhsStarted = false;
	bool bStoryMenuRemoved = false;
	float StoryIntroElapsed = 0.f;
	int32 StoryIntroTypedChars = 0;
	int32 StoryIntroTypeCursor = 0;
	bool bStoryChapterTransition = false;
	int32 StoryTransitionChapter = -1;
	float StoryChapterTransitionElapsed = 0.f;
	bool bInGameplay = false;
	bool bProfileAnnounced = false;
	FString MultiplayerRoleId;
	FString LobbyBrowserSignature;
	FString LobbyRoomSignature;
	float LobbyUiPollAccumulator = 0.f;
	bool bIsSpectating = false;
	bool bResultShown = false;
	bool bInteractHeld = false;
	bool bInteractJustPressed = false;
	bool bRequireInteractRelease = false;
	float InteractHoldElapsed = 0.f;
	bool bGameJoltRequestInFlight = false;
	int32 GameJoltRequestSerial = 0;
	FString PendingGameJoltUsername;
	FString PendingGameJoltToken;
};
