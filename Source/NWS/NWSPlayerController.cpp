#include "NWSPlayerController.h"
#include <stdio.h>

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HttpModule.h"
#include "InputCoreTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/SecureHash.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NWS.h"
#include "NWSCharacterCatalog.h"
#include "NWSCharacter.h"
#include "NWSGameJoltSettings.h"
#include "NWSGameMode.h"
#include "NWSMultiplayerGameMode.h"
#include "NWSMultiplayerGameState.h"
#include "NWSLobbyGameMode.h"
#include "NWSNetworkSubsystem.h"
#include "NWSPlayerState.h"
#include "NWSPhonePanel.h"
#include "NWSPromo.h"
#include "NWSProfileSave.h"
#include "NWSPartPickup.h"
#include "NWSShadowRules.h"
#include "NWSSlateStyle.h"
#include "SNWSStoryIntro.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* MainMenuMapName = TEXT("L_MainMenu");
	const TCHAR* GameplayMapPath = TEXT("/Game/NWS/Maps/L_Gameplay");
	const TCHAR* ProfileSaveSlot = TEXT("NWSProfile");
	const int32 ProfileUserIndex = 0;
}

ANWSPlayerController::ANWSPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	static ConstructorHelpers::FObjectFinder<USoundBase> MenuMusicFinder(
		TEXT("/Game/NWS/Audio/SW_MenuMusic.SW_MenuMusic"));
	if (MenuMusicFinder.Succeeded())
	{
		MenuMusicSound = MenuMusicFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> HoverFinder(
		TEXT("/Game/NWS/Audio/SW_UIHover.SW_UIHover"));
	if (HoverFinder.Succeeded())
	{
		UiHoverSound = HoverFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ClickFinder(
		TEXT("/Game/NWS/Audio/SW_UIClick.SW_UIClick"));
	if (ClickFinder.Succeeded())
	{
		UiClickSound = ClickFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> BackdropMainFinder(
		TEXT("/Game/NWS/UI/T_BackdropMain.T_BackdropMain"));
	if (BackdropMainFinder.Succeeded())
	{
		BackdropMainTexture = BackdropMainFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: T_BackdropMain was not found in /Game/NWS/UI."));
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> BackdropCleanFinder(
		TEXT("/Game/NWS/UI/T_BackdropClean.T_BackdropClean"));
	if (BackdropCleanFinder.Succeeded())
	{
		BackdropCleanTexture = BackdropCleanFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: T_BackdropClean was not found in /Game/NWS/UI."));
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> KillerCardFinder(
		TEXT("/Game/NWS/UI/T_KillerCard.T_KillerCard"));
	if (KillerCardFinder.Succeeded())
	{
		KillerCardTexture = KillerCardFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: T_KillerCard was not found in /Game/NWS/UI."));
	}

	static ConstructorHelpers::FObjectFinder<UTexture2D> EmoteWheelFinder(
		TEXT("/Game/NWS/UI/T_EmoteWheel.T_EmoteWheel"));
	if (EmoteWheelFinder.Succeeded())
	{
		EmoteWheelTexture = EmoteWheelFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: T_EmoteWheel was not found in /Game/NWS/UI."));
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> StoryVhsFinder(
		TEXT("/Game/NWS/Story/SW_StoryVHS.SW_StoryVHS"));
	if (StoryVhsFinder.Succeeded())
	{
		StoryVhsSound = StoryVhsFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> StoryType1Finder(
		TEXT("/Game/NWS/Story/SW_StoryType1.SW_StoryType1"));
	static ConstructorHelpers::FObjectFinder<USoundBase> StoryType2Finder(
		TEXT("/Game/NWS/Story/SW_StoryType2.SW_StoryType2"));
	static ConstructorHelpers::FObjectFinder<USoundBase> StoryType3Finder(
		TEXT("/Game/NWS/Story/SW_StoryType3.SW_StoryType3"));
	if (StoryType1Finder.Succeeded()) { StoryTypeSounds.Add(StoryType1Finder.Object); }
	if (StoryType2Finder.Succeeded()) { StoryTypeSounds.Add(StoryType2Finder.Object); }
	if (StoryType3Finder.Succeeded()) { StoryTypeSounds.Add(StoryType3Finder.Object); }
}

void ANWSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ANWSPlayerController::TogglePauseMenu);
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ANWSPlayerController::TogglePauseMenu);
		InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ANWSPlayerController::HandleEmotePressed);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ANWSPlayerController::HandleInteractPressed);
		InputComponent->BindKey(EKeys::E, IE_Released, this, &ANWSPlayerController::HandleInteractReleased);
		InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ANWSPlayerController::SpectatePrevious);
		InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ANWSPlayerController::SpectateNext);

		if (FParse::Param(FCommandLine::Get(), TEXT("NWSDev")))
		{
			InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ANWSPlayerController::DebugTeleportKillerToLight);
			InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ANWSPlayerController::DebugTeleportToEnemy);
			InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ANWSPlayerController::DebugAimAtEnemy);
			InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ANWSPlayerController::DebugTeleportToPart);
			InputComponent->BindKey(EKeys::F6, IE_Pressed, this, &ANWSPlayerController::DebugTeleportToPanel);
			InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &ANWSPlayerController::DebugGiveAllParts);
			InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ANWSPlayerController::DebugRepairPanel);
			InputComponent->BindKey(EKeys::F9, IE_Pressed, this, &ANWSPlayerController::DebugCallPolice);
			InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &ANWSPlayerController::DebugDamageSurvivors);
			InputComponent->BindKey(EKeys::F12, IE_Pressed, this, &ANWSPlayerController::DebugFinishPoliceTimer);
		}
	}
}

void ANWSPlayerController::BeginPlay()
{
	Super::BeginPlay();

	const bool bServerProxy = HasAuthority() && !IsLocalController();
	if (!bServerProxy)
	{
		LoadProfile();
	}

	const bool bStandalone = GetNetMode() == NM_Standalone;
	if (!IsLocalController())
	{
		// Server-side proxy controllers for remote players never own UI or input.
		return;
	}

	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (LevelName == MainMenuMapName)
	{
		if (bStandalone)
		{
			ShowMainMenu();
			if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevAutoKiller")))
			{
				StartGameWithSelection(TEXT("Killer"), TEXT("Sarmat"));
			}
			if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevStory")))
			{
				HandleStoryChapterSelected(0);
			}
			else if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevStoryPanel")))
			{
				HandleStory();
			}
			else if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevStorySkipIntro")))
			{
				bPlayRequested = true;
				UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryChapter1")), true,
					TEXT("game=/Script/NWS.NWSStoryGameMode"));
			}
			else if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevHouse")))
			{
				bPlayRequested = true;
				UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryHouse")), true,
					TEXT("game=/Script/NWS.NWSStoryGameMode"));
			}
			else if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevForest")))
			{
				bPlayRequested = true;
				UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryForest")), true,
					TEXT("game=/Script/NWS.NWSStoryGameMode"));
			}
			else if (FParse::Param(FCommandLine::Get(), TEXT("NWSDevPark")))
			{
				bPlayRequested = true;
				UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryPark")), true,
					TEXT("game=/Script/NWS.NWSStoryGameMode"));
			}
		}
		else if (GetNetMode() == NM_ListenServer && GetWorld()->GetGameState<ANWSMultiplayerGameState>() == nullptr)
		{
			// The host left a lobby and the resulting menu world is still a listen
			// server without the lobby game state.
			ShowMainMenu();
		}
		else
		{
			ShowLobbyRoom();
		}
	}
	else if (bStandalone)
	{
		EnterGameplay();
	}
	else
	{
		// Multiplayer gameplay: the server game mode spawns pawns and assigns roles.
		// Runtime-spawned arena geometry does not replicate, so every machine builds
		// its own deterministic local copy.
		if (IsLocalController())
		{
			ANWSGameMode::BuildArenaInWorld(GetWorld());
		}

		bInGameplay = false;
		HideGameHud();
		bShowMouseCursor = false;
		FInputModeUIOnly WaitInputMode;
		WaitInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(WaitInputMode);

		UE_LOG(LogNWS, Log, TEXT("NWS NET: Multiplayer gameplay controller ready (net mode=%d). Waiting for role reveal."),
			static_cast<int32>(GetNetMode()));
	}

	if (bStandalone == false && IsLocalController())
	{
		AnnounceProfileToServer();
	}
}

void ANWSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EmoteWheelWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(EmoteWheelWidget.ToSharedRef());
		}
		EmoteWheelWidget.Reset();
	}
	if (LobbyBrowserWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(LobbyBrowserWidget.ToSharedRef());
		}
		LobbyBrowserWidget.Reset();
	}
	if (LobbyRoomWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(LobbyRoomWidget.ToSharedRef());
		}
		LobbyRoomWidget.Reset();
	}
	if (RoleRevealWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(RoleRevealWidget.ToSharedRef());
		}
		RoleRevealWidget.Reset();
	}
	if (StoryChaptersWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(StoryChaptersWidget.ToSharedRef());
		}
		StoryChaptersWidget.Reset();
	}
	if (StoryIntroWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(StoryIntroWidget.ToSharedRef());
		}
		StoryIntroWidget.Reset();
	}
	if (StoryVhsAudioComponent)
	{
		StoryVhsAudioComponent->Stop();
		StoryVhsAudioComponent->DestroyComponent();
		StoryVhsAudioComponent = nullptr;
	}
	if (PauseMenuWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenuWidget.ToSharedRef());
		}
		PauseMenuWidget.Reset();
	}
	HideGameHud();
	bInGameplay = false;
	ClosePlaySetupPanel();
	CloseProfilePanel();
	HideMainMenu();
	Super::EndPlay(EndPlayReason);
}

void ANWSPlayerController::LoadProfile()
{
	if (UGameplayStatics::DoesSaveGameExist(ProfileSaveSlot, ProfileUserIndex))
	{
		Profile = Cast<UNWSProfileSave>(
			UGameplayStatics::LoadGameFromSlot(ProfileSaveSlot, ProfileUserIndex));
	}

	if (!Profile)
	{
		Profile = Cast<UNWSProfileSave>(
			UGameplayStatics::CreateSaveGameObject(UNWSProfileSave::StaticClass()));
		if (!Profile)
		{
			UE_LOG(LogNWS, Error, TEXT("NWS: Could not create the local profile save."));
			return;
		}
		SaveProfile();
	}

	if (Profile->Nickname.TrimStartAndEnd().IsEmpty())
	{
		Profile->Nickname = UNWSProfileSave::GetDefaultNickname();
	}
	if (Profile->SelectedSurvivor.IsEmpty())
	{
		Profile->SelectedSurvivor = TEXT("Alina");
	}
	if (Profile->SelectedRole.IsEmpty())
	{
		Profile->SelectedRole = TEXT("Survivor");
	}
	if (Profile->SelectedKiller.IsEmpty())
	{
		Profile->SelectedKiller = TEXT("Sarmat");
	}

	UE_LOG(LogNWS, Log, TEXT("NWS: Local profile ready (nickname='%s', GameJolt linked=%s)."),
		*Profile->Nickname, Profile->bGameJoltVerified ? TEXT("yes") : TEXT("no"));
}

void ANWSPlayerController::SaveProfile()
{
	if (Profile)
	{
		if (!UGameplayStatics::SaveGameToSlot(Profile, ProfileSaveSlot, ProfileUserIndex))
		{
			UE_LOG(LogNWS, Warning, TEXT("NWS: Could not save the local profile."));
		}
	}
}

void ANWSPlayerController::ShowMainMenu()
{
	bPlayRequested = false;
	bInGameplay = false;
	MultiplayerRoleId.Reset();
	LobbyRoomSignature.Reset();
	HideGameHud();
	if (ReactionWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ReactionWidget.ToSharedRef());
		}
		ReactionWidget.Reset();
	}
	if (MatchResultWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MatchResultWidget.ToSharedRef());
		}
		MatchResultWidget.Reset();
	}
	bResultShown = false;
	bIsSpectating = false;
	bInteractHeld = false;
	bInteractJustPressed = false;
	bRequireInteractRelease = false;
	InteractHoldElapsed = 0.f;
	SpectateTarget.Reset();
	bShowMouseCursor = true;

	TSharedRef<SNWSMainMenu> Menu = SNew(SNWSMainMenu)
		.OnPlay(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandlePlay))
		.OnMultiplayer(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleMultiplayer))
		.OnStory(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleStory))
		.OnProfile(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleProfile))
		.OnExit(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleExit))
		.OnHoverSound(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound))
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropMainTexture));

	MenuWidget = Menu;

	const FString Nickname = Profile ? Profile->Nickname : UNWSProfileSave::GetDefaultNickname();
	const FLinearColor Color = Profile
		? Profile->NicknameColor
		: FLinearColor(0.95f, 0.04f, 0.03f, 1.0f);
	Menu->SetProfileDisplay(Nickname, Color, GetGameJoltAccountLabel());

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Menu, 100);
	}
	else
	{
		UE_LOG(LogNWS, Error, TEXT("NWS: Game viewport is unavailable, the main menu cannot be shown."));
		MenuWidget.Reset();
		return;
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	// The menu is a compound widget, so focus the actual PLAY button instead.
	Menu->FocusPlayButton();
	// Main-menu music was removed intentionally: the menu is now silent.

	UE_LOG(LogNWS, Log, TEXT("NWS: Main menu is ready (version 5.18 ALPHA)."));
}

void ANWSPlayerController::HideMainMenu()
{
	if (MenuWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
		}
		MenuWidget.Reset();
	}
	StopMenuMusic();
}

void ANWSPlayerController::StartMenuMusic()
{
	if (MenuMusicComponent || !MenuMusicSound)
	{
		return;
	}

	MenuMusicComponent = UGameplayStatics::SpawnSound2D(
		this, MenuMusicSound, 0.62f, 1.0f, 0.0f, nullptr, false, false);

	if (MenuMusicComponent)
	{
		UE_LOG(LogNWS, Log, TEXT("NWS: Menu music started."));
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: Menu music could not be started."));
	}
}

void ANWSPlayerController::StopMenuMusic()
{
	if (MenuMusicComponent)
	{
		MenuMusicComponent->Stop();
		MenuMusicComponent->DestroyComponent();
		MenuMusicComponent = nullptr;
	}
}

void ANWSPlayerController::PlayUiHoverSound()
{
	if (UiHoverSound)
	{
		if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, UiHoverSound, 0.35f))
		{
			Audio->SetUISound(true);
		}
	}
}

void ANWSPlayerController::PlayUiClickSound()
{
	if (UiClickSound)
	{
		if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, UiClickSound, 0.55f))
		{
			Audio->SetUISound(true);
		}
	}
}

void ANWSPlayerController::HandlePlay()
{
	if (bPlayRequested || ProfileWidget.IsValid() || PlaySetupWidget.IsValid() || !MenuWidget.IsValid())
	{
		return;
	}

	PlayUiClickSound();

	TSharedRef<SNWSPlaySetupPanel> Panel = SNew(SNWSPlaySetupPanel)
		.SelectedSurvivor(Profile ? Profile->SelectedSurvivor : FString())
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropCleanTexture))
		.KillerCardBrush(NWSStyle::MakeImageBrush(KillerCardTexture))
		.OnBack(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleClosePlaySetup))
		.OnStartGame(FNWSPlayStartRequested::CreateUObject(this, &ANWSPlayerController::StartGameWithSelection))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound));

	PlaySetupWidget = Panel;

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Panel, 105);
	}
	else
	{
		PlaySetupWidget.Reset();
		UE_LOG(LogNWS, Error, TEXT("NWS: Game viewport is unavailable, role selection cannot be shown."));
		return;
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;

	UE_LOG(LogNWS, Log, TEXT("NWS: PLAY pressed. Role selection opened."));
}

void ANWSPlayerController::HandleStory()
{
	if (bPlayRequested || bStoryIntroActive || bStoryChapterTransition || StoryChaptersWidget.IsValid()
		|| ProfileWidget.IsValid() || PlaySetupWidget.IsValid() || !MenuWidget.IsValid())
	{
		return;
	}
	PlayUiClickSound();
	TSharedRef<SNWSStoryChapters> Panel = SNew(SNWSStoryChapters)
		.OnChapterSelected(FNWSStoryChapterSelected::CreateUObject(this, &ANWSPlayerController::HandleStoryChapterSelected))
		.OnBack(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleCloseStoryChapters))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound));
	StoryChaptersWidget = Panel;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Panel, 110);
	}
	else
	{
		StoryChaptersWidget.Reset();
		return;
	}
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: chapter selection opened."));
}

void ANWSPlayerController::CloseStoryChaptersPanel()
{
	if (StoryChaptersWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(StoryChaptersWidget.ToSharedRef());
		}
		StoryChaptersWidget.Reset();
	}
}

void ANWSPlayerController::HandleCloseStoryChapters()
{
	if (!StoryChaptersWidget.IsValid() || bStoryIntroActive || bStoryChapterTransition)
	{
		return;
	}
	CloseStoryChaptersPanel();
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
	if (MenuWidget.IsValid())
	{
		MenuWidget->FocusPlayButton();
	}
}

void ANWSPlayerController::HandleStoryChapterSelected(int32 ChapterIndex)
{
	if ((ChapterIndex != 0 && ChapterIndex != 1) || bStoryIntroActive || StoryIntroWidget.IsValid() || bStoryChapterTransition)
	{
		return;
	}
	if (ChapterIndex == 1)
	{
		bStoryChapterTransition = true;
		StoryTransitionChapter = 1;
		StoryChapterTransitionElapsed = 0.f;
		if (StoryChaptersWidget.IsValid())
		{
			StoryChaptersWidget->SetTransitionAlpha(0.f);
		}
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: chapter II selected; fading to black."));
		return;
	}
	CloseStoryChaptersPanel();
	bStoryIntroActive = true;
	bPlayRequested = true;
	bStoryVhsStarted = false;
	bStoryMenuRemoved = false;
	StoryIntroElapsed = 0.f;
	StoryIntroTypedChars = 0;
	StoryIntroTypeCursor = 0;

	TSharedRef<SNWSStoryIntro> Intro = SNew(SNWSStoryIntro);
	StoryIntroWidget = Intro;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Intro, 150);
	}
	if (MenuMusicComponent)
	{
		MenuMusicComponent->FadeOut(2.1f, 0.f);
	}
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = false;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: chapter I selected; beginning VHS intro."));
}

void ANWSPlayerController::TickStoryChapterTransition(float DeltaSeconds)
{
	StoryChapterTransitionElapsed += DeltaSeconds;
	const float FadeOutSeconds = 0.85f;
	if (StoryChaptersWidget.IsValid())
	{
		StoryChaptersWidget->SetTransitionAlpha(FMath::Clamp(StoryChapterTransitionElapsed / FadeOutSeconds, 0.f, 1.f));
	}
	if (StoryChapterTransitionElapsed < FadeOutSeconds + 0.15f || StoryTransitionChapter != 1)
	{
		return;
	}

	bStoryChapterTransition = false;
	StoryTransitionChapter = -1;
	CloseStoryChaptersPanel();
	HideMainMenu();
	bPlayRequested = true;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: opening chapter II 'никого нет.' at Victory Park."));
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryPark")), true,
		TEXT("game=/Script/NWS.NWSStoryGameMode"));
}

void ANWSPlayerController::PlayStoryTypeSound()
{
	if (StoryTypeSounds.Num() == 0)
	{
		return;
	}
	USoundBase* Sound = StoryTypeSounds[StoryIntroTypeCursor % StoryTypeSounds.Num()];
	StoryIntroTypeCursor++;
	if (Sound)
	{
		const float Pitch = 0.96f + 0.04f * static_cast<float>(StoryIntroTypeCursor % 5) / 4.f;
		UGameplayStatics::SpawnSound2D(this, Sound, 0.46f, Pitch);
	}
}

void ANWSPlayerController::UpdateStoryIntro(float DeltaSeconds)
{
	StoryIntroElapsed += DeltaSeconds;
	if (!StoryIntroWidget.IsValid())
	{
		bStoryIntroActive = false;
		return;
	}
	StoryIntroWidget->SetElapsed(StoryIntroElapsed);
	StoryIntroWidget->Invalidate(EInvalidateWidgetReason::Paint);

	const int32 NewChars = StoryIntroWidget->GetTypedCharCount();
	if (NewChars > StoryIntroTypedChars)
	{
		const int32 Count = FMath::Min(3, NewChars - StoryIntroTypedChars);
		for (int32 i = 0; i < Count; ++i)
		{
			PlayStoryTypeSound();
		}
		StoryIntroTypedChars = NewChars;
	}

	if (!bStoryVhsStarted && StoryIntroElapsed >= SNWSStoryIntro::GetVhsStartTime())
	{
		bStoryVhsStarted = true;
		if (StoryVhsSound)
		{
			StoryVhsAudioComponent = UGameplayStatics::SpawnSound2D(this, StoryVhsSound, 0.38f, 1.f, 0.f, nullptr, false, false);
		}
		if (MenuWidget.IsValid())
		{
			if (GEngine && GEngine->GameViewport)
			{
				GEngine->GameViewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
			}
			MenuWidget.Reset();
		}
		bStoryMenuRemoved = true;
	}
	if (StoryIntroElapsed >= SNWSStoryIntro::GetTotalDuration())
	{
		FinishStoryIntro();
	}
}

void ANWSPlayerController::FinishStoryIntro()
{
	bStoryIntroActive = false;
	if (StoryIntroWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(StoryIntroWidget.ToSharedRef());
		}
		StoryIntroWidget.Reset();
	}
	if (StoryVhsAudioComponent)
	{
		StoryVhsAudioComponent->Stop();
		StoryVhsAudioComponent->DestroyComponent();
		StoryVhsAudioComponent = nullptr;
	}
	if (MenuWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
		}
		MenuWidget.Reset();
	}
	StopMenuMusic();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: VHS intro finished; opening chapter I."));
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryChapter1")), true,
		TEXT("game=/Script/NWS.NWSStoryGameMode"));
}

void ANWSPlayerController::HandleClosePlaySetup()
{
	if (!PlaySetupWidget.IsValid())
	{
		return;
	}

	ClosePlaySetupPanel();

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;

	if (MenuWidget.IsValid())
	{
		MenuWidget->FocusPlayButton();
	}
}

void ANWSPlayerController::ClosePlaySetupPanel()
{
	if (PlaySetupWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PlaySetupWidget.ToSharedRef());
		}
		PlaySetupWidget.Reset();
	}
}

void ANWSPlayerController::StartGameWithSelection(const FString& RoleId, const FString& CharacterId)
{
	if (bPlayRequested)
	{
		return;
	}

	FString ChosenRole = RoleId.TrimStartAndEnd();
	if (!ChosenRole.Equals(TEXT("Killer"), ESearchCase::IgnoreCase))
	{
		ChosenRole = TEXT("Survivor");
	}

	FString ChosenCharacter = CharacterId.TrimStartAndEnd();
	if (ChosenCharacter.IsEmpty() && Profile)
	{
		ChosenCharacter = ChosenRole.Equals(TEXT("Killer"), ESearchCase::IgnoreCase)
			? Profile->SelectedKiller
			: Profile->SelectedSurvivor;
	}
	if (ChosenCharacter.IsEmpty())
	{
		ChosenCharacter = ChosenRole.Equals(TEXT("Killer"), ESearchCase::IgnoreCase)
			? TEXT("Sarmat")
			: TEXT("Alina");
	}

	bPlayRequested = true;
	if (Profile)
	{
		Profile->SelectedRole = ChosenRole;
		if (ChosenRole.Equals(TEXT("Killer"), ESearchCase::IgnoreCase))
		{
			Profile->SelectedKiller = ChosenCharacter;
		}
		else
		{
			Profile->SelectedSurvivor = ChosenCharacter;
		}
		SaveProfile();
	}

	CloseProfilePanel();
	ClosePlaySetupPanel();
	HideMainMenu();

	UE_LOG(LogNWS, Log, TEXT("NWS: Starting game. Role='%s', character='%s', opening %s."),
		*ChosenRole, *ChosenCharacter, GameplayMapPath);
	UGameplayStatics::OpenLevel(this, FName(GameplayMapPath));
}

void ANWSPlayerController::HandleProfile()
{
	if (!MenuWidget.IsValid() || ProfileWidget.IsValid() || PlaySetupWidget.IsValid())
	{
		return;
	}

	PlayUiClickSound();

	TSharedRef<SNWSProfilePanel> Panel = SNew(SNWSProfilePanel)
		.OnClose(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleCloseProfile))
		.OnSaveProfile(FNWSProfileSaveRequested::CreateUObject(this, &ANWSPlayerController::HandleSaveProfile))
		.OnGameJoltLogin(FNWSGameJoltLoginRequested::CreateUObject(this, &ANWSPlayerController::HandleGameJoltLogin))
		.OnRedeemPromo(FNWSProfilePromoRequested::CreateUObject(this, &ANWSPlayerController::HandleRedeemPromoCode))
		.OnGameJoltLogout(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleGameJoltLogout))
		.OnOpenGameJoltRegistration(FSimpleDelegate::CreateUObject(
			this, &ANWSPlayerController::HandleOpenGameJoltRegistration))
		.OnOpenGameJoltSite(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleOpenGameJoltSite))
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropCleanTexture));

	ProfileWidget = Panel;

	if (Profile)
	{
		Panel->SetCurrentProfile(Profile->Nickname, Profile->NicknameColor);
		Panel->SetStoredGameJoltCredentials(Profile->GameJoltUsername, Profile->GameJoltToken);
	}
	{
		const FNWSPromoWallet PromoWallet = NWSPromo::LoadWallet();
		Panel->SetPromoState(PromoWallet.Redeemed.Num(), PromoWallet.Points);
	}

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Panel, 110);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;

	Panel->FocusNicknameBox();
	UpdateGameJoltUi();

	const UNWSGameJoltSettings* Settings = GetDefault<UNWSGameJoltSettings>();
	if (!Settings || !Settings->IsConfigured())
	{
		Panel->SetGameJoltStatus(FString(TEXT("GameJolt \u043D\u0435 \u043D\u0430\u0441\u0442\u0440\u043E\u0435\u043D. \u0423\u043A\u0430\u0436\u0438\u0442\u0435 Game ID \u0438 Private Key \u0432 Project Settings \u2192 NWS - GameJolt.")), false);
	}
	else if (Profile && Profile->bGameJoltVerified && !Profile->GameJoltDisplayName.IsEmpty())
	{
		Panel->SetGameJoltStatus(FString::Printf(
			TEXT("\u0421\u043E\u0445\u0440\u0430\u043D\u0451\u043D\u043D\u044B\u0439 \u0430\u043A\u043A\u0430\u0443\u043D\u0442 GameJolt: %s"),
			*Profile->GameJoltDisplayName), false);
	}
	else
	{
		Panel->SetGameJoltStatus(FString(TEXT("\u0412\u043E\u0439\u0434\u0438\u0442\u0435, \u0447\u0442\u043E\u0431\u044B \u043F\u0440\u0438\u0432\u044F\u0437\u0430\u0442\u044C \u0430\u043A\u043A\u0430\u0443\u043D\u0442 GameJolt.")), false);
	}
}

void ANWSPlayerController::HandleExit()
{
	PlayUiClickSound();
	UE_LOG(LogNWS, Log, TEXT("NWS: EXIT pressed."));
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ANWSPlayerController::HandleEmotePressed()
{
	if (!bInGameplay || PauseMenuWidget.IsValid() || EmoteWheelWidget.IsValid())
	{
		return;
	}

	ANWSCharacter* EmoteCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!EmoteCharacter)
	{
		return;
	}

	EmoteCharacter->StopEmoteAndMovement();
	const bool bEmotesAvailable = EmoteCharacter->CanPlayEmotes();

	TSharedRef<SNWSEmoteWheel> Wheel = SNew(SNWSEmoteWheel)
		.EmotesAvailable(bEmotesAvailable)
		.WheelBrush(NWSStyle::MakeImageBrush(EmoteWheelTexture))
		.OnSelect(FNWSEmoteSelected::CreateUObject(this, &ANWSPlayerController::HandleEmoteSelected))
		.OnCancel(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleEmoteCancelled))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound));

	EmoteWheelWidget = Wheel;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Wheel, 180);
	}

	bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Wheel);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UE_LOG(LogNWS, Log, TEXT("NWS: Emote wheel opened (emotes available=%s)."),
		bEmotesAvailable ? TEXT("yes") : TEXT("no"));
}

void ANWSPlayerController::HandleEmoteSelected(const FString& EmoteId)
{
	if (!EmoteWheelWidget.IsValid())
	{
		return;
	}

	CloseEmoteWheelUi();

	ANWSCharacter* EmoteCharacter = Cast<ANWSCharacter>(GetPawn());
	if (EmoteCharacter && EmoteCharacter->StartEmote(EmoteId))
	{
		UE_LOG(LogNWS, Log, TEXT("NWS: Emote selected: '%s'."), *EmoteId);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: Emote '%s' could not start."), *EmoteId);
	}
}

void ANWSPlayerController::HandleEmoteCancelled()
{
	if (!EmoteWheelWidget.IsValid())
	{
		return;
	}

	CloseEmoteWheelUi();
	UE_LOG(LogNWS, Log, TEXT("NWS: Emote wheel closed without a selection."));
}

void ANWSPlayerController::CloseEmoteWheelUi()
{
	if (EmoteWheelWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(EmoteWheelWidget.ToSharedRef());
		}
		EmoteWheelWidget.Reset();
	}

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bShowMouseCursor = false;
}

void ANWSPlayerController::TogglePauseMenu()
{
	if (!bInGameplay || EmoteWheelWidget.IsValid() || GetNetMode() != NM_Standalone)
	{
		return;
	}

	if (PauseMenuWidget.IsValid())
	{
		ClosePauseMenuUi(true, true);
		return;
	}

	ShowPauseMenu();
}

void ANWSPlayerController::ShowPauseMenu()
{
	if (!bInGameplay || PauseMenuWidget.IsValid())
	{
		return;
	}

	UGameplayStatics::SetGamePaused(this, true);
	HideGameHud();
	bShowMouseCursor = true;

	const FString RoleId = GetSelectedRoleId();
	const FString CharacterId = GetSelectedCharacterId();
	const FString CharacterName = NWSCharacters::GetCharacterDisplayName(RoleId, CharacterId);

	TSharedRef<SNWSPauseMenu> Pause = SNew(SNWSPauseMenu)
		.RoleId(RoleId)
		.CharacterName(CharacterName)
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropCleanTexture))
		.OnResume(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleResumeGame))
		.OnRestart(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleRestartGame))
		.OnReturnToMenu(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleReturnToMenu))
		.OnExitGame(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleExitFromPause))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound));

	PauseMenuWidget = Pause;

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Pause, 200);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Pause);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UE_LOG(LogNWS, Log, TEXT("NWS: Pause menu opened (role=%s, character=%s)."), *RoleId, *CharacterId);
}

void ANWSPlayerController::ClosePauseMenuUi(bool bUnpauseGame, bool bShowHudAfter)
{
	if (PauseMenuWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenuWidget.ToSharedRef());
		}
		PauseMenuWidget.Reset();
	}

	if (bUnpauseGame)
	{
		UGameplayStatics::SetGamePaused(this, false);
	}

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bShowMouseCursor = false;

	if (bShowHudAfter)
	{
		ShowGameHud();
	}
	else
	{
		HideGameHud();
	}
}

void ANWSPlayerController::HandleResumeGame()
{
	ClosePauseMenuUi(true, true);
	UE_LOG(LogNWS, Log, TEXT("NWS: Gameplay resumed."));
}

void ANWSPlayerController::HandleRestartGame()
{
	ClosePauseMenuUi(true, false);
	HideGameHud();
	bInGameplay = false;

	UE_LOG(LogNWS, Log, TEXT("NWS: Restarting gameplay from the pause menu."));
	UGameplayStatics::OpenLevel(this, FName(GameplayMapPath));
}

void ANWSPlayerController::HandleReturnToMenu()
{
	ClosePauseMenuUi(true, false);
	HideGameHud();
	bInGameplay = false;

	UE_LOG(LogNWS, Log, TEXT("NWS: Returning to the main menu from the pause menu."));
	UGameplayStatics::OpenLevel(this, FName(MainMenuMapName));
}

void ANWSPlayerController::HandleExitFromPause()
{
	ClosePauseMenuUi(true, false);
	HideGameHud();
	bInGameplay = false;

	UE_LOG(LogNWS, Log, TEXT("NWS: EXIT pressed in the pause menu."));
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ANWSPlayerController::HandleCloseProfile()
{
	PlayUiClickSound();
	CloseProfilePanel();

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;

	if (MenuWidget.IsValid())
	{
		MenuWidget->FocusPlayButton();
	}
}

void ANWSPlayerController::CloseProfilePanel()
{
	if (ProfileWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ProfileWidget.ToSharedRef());
		}
		ProfileWidget.Reset();
	}
}

void ANWSPlayerController::HandleSaveProfile(const FString& NewNickname, const FLinearColor& NewColor)
{
	PlayUiClickSound();
	if (!Profile)
	{
		return;
	}

	FString CleanNickname = NewNickname.TrimStartAndEnd().Left(24);
	if (CleanNickname.IsEmpty())
	{
		if (ProfileWidget.IsValid())
		{
			ProfileWidget->SetProfileStatus(FString(TEXT("\u041D\u0438\u043A\u043D\u0435\u0439\u043C \u043D\u0435 \u043C\u043E\u0436\u0435\u0442 \u0431\u044B\u0442\u044C \u043F\u0443\u0441\u0442\u044B\u043C.")), true);
		}
		return;
	}

	Profile->Nickname = CleanNickname;
	Profile->NicknameColor = NewColor;
	SaveProfile();
	UpdateMenuProfileDisplay();

	if (ProfileWidget.IsValid())
	{
		ProfileWidget->SetCurrentProfile(Profile->Nickname, Profile->NicknameColor);
		ProfileWidget->SetProfileStatus(FString(TEXT("\u041F\u0440\u043E\u0444\u0438\u043B\u044C \u0441\u043E\u0445\u0440\u0430\u043D\u0451\u043D.")), false);
	}

	UE_LOG(LogNWS, Log, TEXT("NWS: Profile saved (nickname=%s)."), *Profile->Nickname);
}

void ANWSPlayerController::HandleRedeemPromoCode(const FString& Code)
{
	PlayUiClickSound();
	FString Message;
	int32 TotalPoints = 0;
	int32 RedeemedCount = 0;
	const bool bSuccess = NWSPromo::Redeem(Code.TrimStartAndEnd(), Message, TotalPoints, RedeemedCount);
	if (ProfileWidget.IsValid())
	{
		ProfileWidget->SetPromoStatus(Message, !bSuccess);
		if (bSuccess)
		{
			const FNWSPromoWallet Wallet = NWSPromo::LoadWallet();
			ProfileWidget->SetPromoState(Wallet.Redeemed.Num(), Wallet.Points);
			ProfileWidget->ClearPromoInput();
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS PROMO: %s (%s)"), bSuccess ? TEXT("success") : TEXT("rejected"), *Message);
}

FString ANWSPlayerController::GetGameJoltAccountLabel() const
{
	if (Profile && Profile->bGameJoltVerified && !Profile->GameJoltDisplayName.IsEmpty())
	{
		return FString::Printf(TEXT("GAMEJOLT: %s"), *Profile->GameJoltDisplayName);
	}
	return FString(TEXT("GAMEJOLT: \u0413\u041E\u0421\u0422\u042C"));
}

void ANWSPlayerController::UpdateMenuProfileDisplay()
{
	if (MenuWidget.IsValid() && Profile)
	{
		MenuWidget->SetProfileDisplay(Profile->Nickname, Profile->NicknameColor, GetGameJoltAccountLabel());
	}
}

void ANWSPlayerController::UpdateGameJoltUi()
{
	UpdateMenuProfileDisplay();

	if (ProfileWidget.IsValid() && Profile)
	{
		const bool bSignedIn = Profile->bGameJoltVerified && !Profile->GameJoltDisplayName.IsEmpty();
		const FString AccountMessage = bSignedIn
			? FString::Printf(TEXT("\u0412\u044B \u0432\u043E\u0448\u043B\u0438 \u043A\u0430\u043A %s"), *Profile->GameJoltDisplayName)
			: FString(TEXT("\u0412\u0445\u043E\u0434 \u043D\u0435 \u0432\u044B\u043F\u043E\u043B\u043D\u0435\u043D."));
		ProfileWidget->SetGameJoltAccountState(AccountMessage, bSignedIn);
	}
}

FString ANWSPlayerController::BuildGameJoltApiUrl(
	const FString& Endpoint, const TArray<TPair<FString, FString>>& InParams) const
{
	const UNWSGameJoltSettings* Settings = GetDefault<UNWSGameJoltSettings>();
	if (!Settings || !Settings->IsConfigured())
	{
		return FString();
	}

	TArray<TPair<FString, FString>> Params = InParams;

	FString Query;
	for (const TPair<FString, FString>& Param : Params)
	{
		if (!Query.IsEmpty())
		{
			Query += TEXT("&");
		}
		Query += Param.Key + TEXT("=") + FGenericPlatformHttp::UrlEncode(Param.Value);
	}
	if (!Query.IsEmpty())
	{
		Query += TEXT("&");
	}
	// GameJolt signs the raw URL, so game_id and format are appended after the
	// endpoint parameters, matching the official SDK ordering.
	Query += TEXT("game_id=") + FGenericPlatformHttp::UrlEncode(Settings->GameId.TrimStartAndEnd());
	Query += TEXT("&format=json");

	FString BaseUrl = UNWSGameJoltSettings::GetApiBaseUrl();
	while (BaseUrl.EndsWith(TEXT("/")))
	{
		BaseUrl.LeftChopInline(1);
	}
	FString FullEndpoint = Endpoint;
	if (!FullEndpoint.StartsWith(TEXT("/")))
	{
		FullEndpoint = FString(TEXT("/")) + FullEndpoint;
	}

	const FString UnsignedUrl = BaseUrl + FullEndpoint + TEXT("?") + Query;
	const FString Signature = FMD5::HashAnsiString(
		*(UnsignedUrl + Settings->PrivateKey.TrimStartAndEnd()));

	return UnsignedUrl + TEXT("&signature=") + Signature;
}

void ANWSPlayerController::SendGameJoltHttpRequest(const FString& Url, int32 RequestSerial, bool bUserLookup)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetVerb(TEXT("GET"));
	Request->SetURL(Url);
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("NWS/5.5-ALPHA"));
	Request->SetTimeout(15.f);

	TWeakObjectPtr<ANWSPlayerController> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis, RequestSerial, bUserLookup](FHttpRequestPtr, FHttpResponsePtr Response, bool bSucceeded)
		{
			if (ANWSPlayerController* Controller = WeakThis.Get())
			{
				const int32 ResponseCode = Response.IsValid() ? Response->GetResponseCode() : 0;
				const FString Body = Response.IsValid() ? Response->GetContentAsString() : FString();
				Controller->HandleGameJoltResponse(Body, ResponseCode, bSucceeded, RequestSerial, bUserLookup);
			}
		});

	if (!Request->ProcessRequest())
	{
		bGameJoltRequestInFlight = false;
		if (ProfileWidget.IsValid())
		{
			ProfileWidget->SetGameJoltStatus(
				FString(TEXT("\u041E\u0448\u0438\u0431\u043A\u0430 \u0441\u0435\u0442\u0438.")), true);
		}
	}
}

void ANWSPlayerController::HandleGameJoltLogin(const FString& Username, const FString& GameToken)
{
	PlayUiClickSound();
	if (!ProfileWidget.IsValid() || bGameJoltRequestInFlight)
	{
		if (ProfileWidget.IsValid() && bGameJoltRequestInFlight)
		{
			ProfileWidget->SetGameJoltStatus(
				FString(TEXT("\u0417\u0430\u043F\u0440\u043E\u0441 \u0443\u0436\u0435 \u043E\u0442\u043F\u0440\u0430\u0432\u043B\u0435\u043D. \u041F\u043E\u0434\u043E\u0436\u0434\u0438\u0442\u0435...")), false);
		}
		return;
	}

	const UNWSGameJoltSettings* Settings = GetDefault<UNWSGameJoltSettings>();
	if (!Settings || !Settings->IsConfigured())
	{
		ProfileWidget->SetGameJoltStatus(FString(TEXT("GameJolt \u043D\u0435 \u043D\u0430\u0441\u0442\u0440\u043E\u0435\u043D. \u0423\u043A\u0430\u0436\u0438\u0442\u0435 Game ID \u0438 Private Key \u0432 Project Settings \u2192 NWS - GameJolt.")), false);
		return;
	}

	const FString CleanUser = Username.TrimStartAndEnd();
	const FString CleanToken = GameToken.TrimStartAndEnd();
	if (CleanUser.IsEmpty() || CleanToken.IsEmpty())
	{
		ProfileWidget->SetGameJoltStatus(FString(TEXT("\u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u043B\u043E\u0433\u0438\u043D \u0438 \u0438\u0433\u0440\u043E\u0432\u043E\u0439 \u0442\u043E\u043A\u0435\u043D GameJolt.")), true);
		return;
	}

	TArray<TPair<FString, FString>> AuthParams;
	AuthParams.Emplace(TEXT("username"), CleanUser);
	AuthParams.Emplace(TEXT("user_token"), CleanToken);
	const FString AuthUrl = BuildGameJoltApiUrl(TEXT("/users/auth/"), AuthParams);
	if (AuthUrl.IsEmpty())
	{
		ProfileWidget->SetGameJoltStatus(FString(TEXT("\u041E\u0448\u0438\u0431\u043A\u0430 \u0441\u0435\u0442\u0438.")), true);
		return;
	}

	PendingGameJoltUsername = CleanUser;
	PendingGameJoltToken = CleanToken;
	bGameJoltRequestInFlight = true;
	const int32 RequestSerial = ++GameJoltRequestSerial;
	ProfileWidget->SetGameJoltStatus(
		FString(TEXT("\u041F\u0440\u043E\u0432\u0435\u0440\u044F\u0435\u043C \u0430\u043A\u043A\u0430\u0443\u043D\u0442 GameJolt...")), false);

	UE_LOG(LogNWS, Log, TEXT("NWS: GameJolt auth request sent for user '%s'."), *CleanUser);
	SendGameJoltHttpRequest(AuthUrl, RequestSerial, false);
}

void ANWSPlayerController::HandleGameJoltResponse(
	const FString& ResponseBody, int32 ResponseCode, bool bRequestSucceeded,
	int32 RequestSerial, bool bUserLookup)
{
	if (RequestSerial != GameJoltRequestSerial)
	{
		return;
	}

	auto ShowError = [this](const FString& Message)
	{
		bGameJoltRequestInFlight = false;
		if (ProfileWidget.IsValid())
		{
			ProfileWidget->SetGameJoltStatus(FString::Printf(
				TEXT("\u041D\u0435 \u0443\u0434\u0430\u043B\u043E\u0441\u044C \u0432\u043E\u0439\u0442\u0438: %s"), *Message), true);
		}
		UE_LOG(LogNWS, Warning, TEXT("NWS: GameJolt auth failed: %s"), *Message);
	};

	if (!Profile)
	{
		bGameJoltRequestInFlight = false;
		return;
	}

	if (!bRequestSucceeded || ResponseCode != 200)
	{
		ShowError(FString(TEXT("\u041E\u0448\u0438\u0431\u043A\u0430 \u0441\u0435\u0442\u0438.")));
		return;
	}
	if (ResponseBody.IsEmpty())
	{
		ShowError(FString(TEXT("\u041F\u0443\u0441\u0442\u043E\u0439 \u043E\u0442\u0432\u0435\u0442 GameJolt.")));
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	const TSharedPtr<FJsonObject>* ResponseObjectPtr = nullptr;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()
		|| !Root->TryGetObjectField(TEXT("response"), ResponseObjectPtr) || !ResponseObjectPtr)
	{
		ShowError(FString(TEXT("\u041D\u0435 \u0443\u0434\u0430\u043B\u043E\u0441\u044C \u0440\u0430\u0437\u043E\u0431\u0440\u0430\u0442\u044C \u043E\u0442\u0432\u0435\u0442 GameJolt.")));
		return;
	}

	const TSharedPtr<FJsonObject> ResponseObject = *ResponseObjectPtr;
	FString SuccessText;
	bool bSuccess = false;
	if (ResponseObject->TryGetStringField(TEXT("success"), SuccessText))
	{
		bSuccess = SuccessText.Equals(TEXT("true"), ESearchCase::IgnoreCase);
	}
	else if (!ResponseObject->TryGetBoolField(TEXT("success"), bSuccess))
	{
		double SuccessNumber = 0.0;
		if (ResponseObject->TryGetNumberField(TEXT("success"), SuccessNumber))
		{
			bSuccess = SuccessNumber != 0.0;
		}
	}

	if (!bSuccess)
	{
		FString Message;
		ResponseObject->TryGetStringField(TEXT("message"), Message);
		if (Message.IsEmpty())
		{
			Root->TryGetStringField(TEXT("message"), Message);
		}
		if (Message.IsEmpty())
		{
			Message = FString::Printf(TEXT("HTTP %d"), ResponseCode);
		}
		ShowError(Message);
		return;
	}

	// Step 1 succeeded. /users/auth/ only validates the token, so ask /users/
	// for the actual profile record next.
	if (!bUserLookup)
	{
		const UNWSGameJoltSettings* Settings = GetDefault<UNWSGameJoltSettings>();
		if (!Settings || !Settings->IsConfigured())
		{
			ShowError(FString(TEXT("\u041E\u0448\u0438\u0431\u043A\u0430 \u0441\u0435\u0442\u0438.")));
			return;
		}

		TArray<TPair<FString, FString>> UserParams;
		UserParams.Emplace(TEXT("username"), PendingGameJoltUsername);
		const FString UserUrl = BuildGameJoltApiUrl(TEXT("/users/"), UserParams);
		if (UserUrl.IsEmpty())
		{
			ShowError(FString(TEXT("\u041E\u0448\u0438\u0431\u043A\u0430 \u0441\u0435\u0442\u0438.")));
			return;
		}

		if (ProfileWidget.IsValid())
		{
			ProfileWidget->SetGameJoltStatus(
				FString(TEXT("\u041F\u0440\u043E\u0432\u0435\u0440\u044F\u0435\u043C \u0430\u043A\u043A\u0430\u0443\u043D\u0442 GameJolt...")), false);
		}
		SendGameJoltHttpRequest(UserUrl, RequestSerial, true);
		return;
	}

	// Step 2: parse users[] from /users/.
	const TArray<TSharedPtr<FJsonValue>>* Users = nullptr;
	if (!ResponseObject->TryGetArrayField(TEXT("users"), Users) || !Users || Users->Num() == 0
		|| !(*Users)[0].IsValid() || !(*Users)[0]->AsObject().IsValid())
	{
		ShowError(FString(TEXT("\u041D\u0435 \u0443\u0434\u0430\u043B\u043E\u0441\u044C \u0440\u0430\u0437\u043E\u0431\u0440\u0430\u0442\u044C \u043E\u0442\u0432\u0435\u0442 GameJolt.")));
		return;
	}

	const TSharedPtr<FJsonObject> UserObject = (*Users)[0]->AsObject();
	FString UserId;
	if (!UserObject->TryGetStringField(TEXT("id"), UserId))
	{
		double NumericId = 0.0;
		if (UserObject->TryGetNumberField(TEXT("id"), NumericId))
		{
			UserId = FString::Printf(TEXT("%.0f"), NumericId);
		}
	}

	FString Username;
	FString DisplayName;
	UserObject->TryGetStringField(TEXT("username"), Username);
	if (!UserObject->TryGetStringField(TEXT("display_name"), DisplayName) || DisplayName.IsEmpty())
	{
		DisplayName = Username.IsEmpty() ? PendingGameJoltUsername : Username;
	}

	Profile->GameJoltUsername = Username.IsEmpty() ? PendingGameJoltUsername : Username;
	Profile->GameJoltDisplayName = DisplayName;
	Profile->GameJoltUserId = UserId;
	Profile->GameJoltToken = PendingGameJoltToken;
	Profile->bGameJoltVerified = true;
	bGameJoltRequestInFlight = false;
	SaveProfile();

	if (ProfileWidget.IsValid())
	{
		ProfileWidget->SetGameJoltStatus(FString::Printf(
			TEXT("\u0412\u0445\u043E\u0434 \u0432\u044B\u043F\u043E\u043B\u043D\u0435\u043D: %s"), *DisplayName), false);
	}
	UpdateGameJoltUi();

	UE_LOG(LogNWS, Log, TEXT("NWS: GameJolt auth succeeded for '%s' (id %s)."),
		*Profile->GameJoltUsername, *Profile->GameJoltUserId);
}

void ANWSPlayerController::HandleGameJoltLogout()
{
	PlayUiClickSound();
	if (!Profile)
	{
		return;
	}

	// Invalidate any request that is still in flight.
	++GameJoltRequestSerial;
	bGameJoltRequestInFlight = false;
	PendingGameJoltUsername.Empty();
	PendingGameJoltToken.Empty();

	Profile->GameJoltUsername.Empty();
	Profile->GameJoltDisplayName.Empty();
	Profile->GameJoltUserId.Empty();
	Profile->GameJoltToken.Empty();
	Profile->bGameJoltVerified = false;
	SaveProfile();
	UpdateGameJoltUi();

	if (ProfileWidget.IsValid())
	{
		ProfileWidget->SetGameJoltStatus(
			FString(TEXT("\u0412\u044B \u0432\u044B\u0448\u043B\u0438 \u0438\u0437 \u0430\u043A\u043A\u0430\u0443\u043D\u0442\u0430 GameJolt.")), false);
	}
}

void ANWSPlayerController::HandleOpenGameJoltRegistration()
{
	PlayUiClickSound();
	const FString Url = UNWSGameJoltSettings::GetJoinUrl();
	FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
}

void ANWSPlayerController::HandleOpenGameJoltSite()
{
	PlayUiClickSound();
	const FString Url = UNWSGameJoltSettings::GetSiteUrl();
	FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
}

FString ANWSPlayerController::GetSelectedRoleId() const
{
	if (!MultiplayerRoleId.IsEmpty())
	{
		return NWSCharacters::IsKillerRole(MultiplayerRoleId)
			? FString(TEXT("Killer"))
			: FString(TEXT("Survivor"));
	}

	return (Profile && NWSCharacters::IsKillerRole(Profile->SelectedRole))
		? FString(TEXT("Killer"))
		: FString(TEXT("Survivor"));
}

FString ANWSPlayerController::GetSelectedCharacterId() const
{
	const bool bKillerNow = NWSCharacters::IsKillerRole(GetSelectedRoleId());
	if (!Profile)
	{
		return bKillerNow ? FString(TEXT("Sarmat")) : FString(TEXT("Alina"));
	}

	if (bKillerNow)
	{
		return Profile->SelectedKiller.IsEmpty() ? FString(TEXT("Sarmat")) : Profile->SelectedKiller;
	}

	return Profile->SelectedSurvivor.IsEmpty() ? FString(TEXT("Alina")) : Profile->SelectedSurvivor;
}

void ANWSPlayerController::ShowGameHud()
{
	if (!bInGameplay || GameHudWidget.IsValid() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	const FString RoleId = GetSelectedRoleId();
	const FString CharacterId = GetSelectedCharacterId();
	const FString CharacterName = NWSCharacters::GetCharacterDisplayName(RoleId, CharacterId);

	TSharedRef<SNWSGameHud> Hud = SNew(SNWSGameHud)
		.RoleId(RoleId)
		.CharacterName(CharacterName)
		.ShowPauseHint(GetNetMode() == NM_Standalone);

	GameHudWidget = Hud;
	GEngine->GameViewport->AddViewportWidgetContent(Hud, 50);
	UE_LOG(LogNWS, Log, TEXT("NWS: Gameplay HUD shown (role=%s, character=%s)."), *RoleId, *CharacterId);
}

void ANWSPlayerController::HideGameHud()
{
	HideMultiplayerHud();
	if (GameHudWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(GameHudWidget.ToSharedRef());
		}
		GameHudWidget.Reset();
	}
}

void ANWSPlayerController::EnterGameplay()
{
	// Game mode starts without a default pawn, so the menu stays a pure UI screen.
	// The selected player character is spawned manually once the gameplay map is loaded.
	bInGameplay = true;
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bShowMouseCursor = false;

	if (ANWSGameMode* GameMode = GetWorld()->GetAuthGameMode<ANWSGameMode>())
	{
		GameMode->BuildArena();
	}

	SpawnSurvivor();
	ShowGameHud();
}

FTransform ANWSPlayerController::GetSurvivorStartTransform() const
{
	if (AActor* StartActor = UGameplayStatics::GetActorOfClass(GetWorld(), APlayerStart::StaticClass()))
	{
		return StartActor->GetActorTransform();
	}

	return FTransform(FRotator(0.f, 0.f, 0.f), FVector(-1500.f, -500.f, 110.f));
}

void ANWSPlayerController::SpawnSurvivor()
{
	if (GetPawn() != nullptr)
	{
		return;
	}

	const FTransform SpawnTransform = GetSurvivorStartTransform();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ANWSCharacter* PlayerCharacter = GetWorld()->SpawnActor<ANWSCharacter>(
		ANWSCharacter::StaticClass(), SpawnTransform, SpawnParameters);

	if (PlayerCharacter == nullptr)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS: Could not spawn the player character."));
		return;
	}

	Possess(PlayerCharacter);
	const FString RoleId = Profile ? Profile->SelectedRole : FString(TEXT("Survivor"));
	const FString CharacterId = Profile
		? (RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase)
			? Profile->SelectedKiller
			: Profile->SelectedSurvivor)
		: FString();
	PlayerCharacter->ApplyRole(RoleId, CharacterId);
	SetControlRotation(SpawnTransform.Rotator());

	UE_LOG(LogNWS, Log, TEXT("NWS: Player character spawned at %s (role=%s, character=%s)."),
		*PlayerCharacter->GetActorLocation().ToString(), *RoleId, *CharacterId);
}

UNWSNetworkSubsystem* ANWSPlayerController::GetNetworkSubsystem() const
{
	UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UNWSNetworkSubsystem>() : nullptr;
}

void ANWSPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bStoryIntroActive)
	{
		UpdateStoryIntro(DeltaSeconds);
	}
	if (bStoryChapterTransition)
	{
		TickStoryChapterTransition(DeltaSeconds);
		return;
	}

	if (bInGameplay && GetNetMode() != NM_Standalone)
	{
		TickMultiplayerMatch(DeltaSeconds);
	}

	if (!LobbyBrowserWidget.IsValid() && !LobbyRoomWidget.IsValid())
	{
		return;
	}

	LobbyUiPollAccumulator += DeltaSeconds;
	if (LobbyUiPollAccumulator < 0.2f)
	{
		return;
	}
	LobbyUiPollAccumulator = 0.f;

	if (LobbyBrowserWidget.IsValid())
	{
		UpdateLobbyBrowserUi();
	}
	else if (LobbyRoomWidget.IsValid())
	{
		UpdateLobbyRoomUi();
	}
}

void ANWSPlayerController::HandleMultiplayer()
{
	if (bPlayRequested || !MenuWidget.IsValid() || ProfileWidget.IsValid() || PlaySetupWidget.IsValid())
	{
		return;
	}

	PlayUiClickSound();
	HideMainMenu();
	LobbyBrowserSignature.Reset();
	LobbyUiPollAccumulator = 0.f;

	const FString Nickname = (Profile && !Profile->Nickname.IsEmpty())
		? Profile->Nickname
		: FString(TEXT("\u0418\u0413\u0420\u041E\u041A"));

	TSharedRef<SNWSLobbyBrowser> Browser = SNew(SNWSLobbyBrowser)
		.InitialLobbyName(FString::Printf(TEXT("\u041B\u041E\u0411\u0411\u0418 %s"), *Nickname.Left(14)))
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropCleanTexture))
		.OnBack(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleLobbyBack))
		.OnRefresh(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleLobbyRefresh))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound))
		.OnJoinLobby(FNWSLobbyJoinRequested::CreateUObject(this, &ANWSPlayerController::HandleLobbyJoin))
		.OnCreateLobby(FNWSLobbyCreateRequested::CreateUObject(this, &ANWSPlayerController::HandleLobbyCreate))
		.OnDirectConnect(FNWSLobbyDirectConnectRequested::CreateUObject(this, &ANWSPlayerController::HandleLobbyDirectConnect));

	LobbyBrowserWidget = Browser;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Browser, 110);
	}
	else
	{
		LobbyBrowserWidget.Reset();
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Game viewport is unavailable, lobby browser cannot be shown."));
		ShowMainMenu();
		return;
	}

	bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		Net->FindLobbies();
	}
	else
	{
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Network subsystem is unavailable."));
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Multiplayer browser opened."));
}

void ANWSPlayerController::CloseLobbyBrowser()
{
	if (LobbyBrowserWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(LobbyBrowserWidget.ToSharedRef());
		}
		LobbyBrowserWidget.Reset();
	}
}

void ANWSPlayerController::HandleLobbyBack()
{
	PlayUiClickSound();
	CloseLobbyBrowser();
	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		Net->CancelSearch();
	}
	LobbyBrowserSignature.Reset();
	ShowMainMenu();
}

void ANWSPlayerController::HandleLobbyRefresh()
{
	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		LobbyBrowserSignature.Reset();
		Net->FindLobbies();
	}
}

void ANWSPlayerController::HandleLobbyCreate(const FString& LobbyName, int32 MaxPlayers)
{
	if (!LobbyBrowserWidget.IsValid())
	{
		return;
	}

	const FString Nickname = (Profile && !Profile->Nickname.IsEmpty())
		? Profile->Nickname
		: FString(TEXT("\u0418\u0413\u0420\u041E\u041A"));
	FString CleanName = LobbyName.TrimStartAndEnd().Left(32);
	if (CleanName.IsEmpty())
	{
		CleanName = FString::Printf(TEXT("\u041B\u041E\u0411\u0411\u0418 %s"), *Nickname.Left(14));
	}

	UNWSNetworkSubsystem* Net = GetNetworkSubsystem();
	if (!Net)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Network subsystem is unavailable."));
		return;
	}

	if (Net->HostLobby(CleanName, FMath::Clamp(MaxPlayers, 2, 8), Nickname))
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby create requested '%s' (max=%d)."), *CleanName, MaxPlayers);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Lobby create failed: %s"), *Net->GetLastError());
	}
}

void ANWSPlayerController::HandleLobbyJoin(int32 EntryIndex)
{
	if (!LobbyBrowserWidget.IsValid())
	{
		return;
	}

	UNWSNetworkSubsystem* Net = GetNetworkSubsystem();
	if (!Net)
	{
		return;
	}

	if (Net->JoinLobby(EntryIndex, this))
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby join requested (entry=%d)."), EntryIndex);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Lobby join failed: %s"), *Net->GetLastError());
	}
}

void ANWSPlayerController::HandleLobbyDirectConnect(const FString& Address)
{
	if (!LobbyBrowserWidget.IsValid())
	{
		return;
	}

	UNWSNetworkSubsystem* Net = GetNetworkSubsystem();
	if (Net && Net->ConnectDirect(Address, this))
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Direct connect requested to '%s'."), *Address);
	}
}

void ANWSPlayerController::UpdateLobbyBrowserUi()
{
	if (!LobbyBrowserWidget.IsValid())
	{
		return;
	}

	UNWSNetworkSubsystem* Net = GetNetworkSubsystem();
	if (!Net)
	{
		return;
	}
	Net->PollRelay();

	const TArray<FNWSLobbyListEntry>& Entries = Net->GetLobbyEntries();
	FString Signature = FString::Printf(
		TEXT("N%d|SB%d|J%d|E%s"),
		Entries.Num(),
		Net->IsSearchInProgress() ? 1 : 0,
		Net->IsJoiningLobby() ? 1 : 0,
		*Net->GetLastError());
	for (const FNWSLobbyListEntry& Entry : Entries)
	{
		Signature += FString::Printf(TEXT("|%s~%s~%d"), *Entry.LobbyName, *Entry.HostName, Entry.MaxPlayers);
	}

	if (Signature == LobbyBrowserSignature)
	{
		return;
	}
	LobbyBrowserSignature = Signature;
	LobbyBrowserWidget->SetLobbyList(Entries, Net->IsSearchInProgress(), Net->GetLastError());
}

void ANWSPlayerController::ShowLobbyRoom()
{
	if (LobbyRoomWidget.IsValid())
	{
		return;
	}

	bPlayRequested = false;
	bInGameplay = false;
	HideGameHud();
	LobbyRoomSignature.Reset();
	LobbyUiPollAccumulator = 0.f;

	TSharedRef<SNWSLobbyRoom> Room = SNew(SNWSLobbyRoom)
		.BackdropBrush(NWSStyle::MakeImageBrush(BackdropCleanTexture))
		.OnStart(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleHostStartPressed))
		.OnLeave(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleLeaveLobbyPressed))
		.OnCopyInvite(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleCopyInviteCode))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound));

	LobbyRoomWidget = Room;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Room, 120);
	}
	else
	{
		LobbyRoomWidget.Reset();
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Game viewport is unavailable, lobby room cannot be shown."));
		return;
	}

	bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Lobby room UI shown (net mode=%d)."), static_cast<int32>(GetNetMode()));
}

void ANWSPlayerController::UpdateLobbyRoomUi()
{
	{
		FILE* DebugFile = nullptr;
		if (fopen_s(&DebugFile, "C:/Users/BushidoPC/AppData/Local/Temp/NWS_Relay_StepC_UpdateRoom.txt", "a") == 0 && DebugFile)
		{
			fputs("UpdateLobbyRoomUi\n", DebugFile);
			fclose(DebugFile);
		}
	}
	if (!LobbyRoomWidget.IsValid() || !GetWorld())
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!State)
	{
		return;
	}

	ANWSPlayerState* LocalState = GetPlayerState<ANWSPlayerState>();
	TArray<FString> Lines;
	for (APlayerState* RawPlayerState : State->PlayerArray)
	{
		ANWSPlayerState* LobbyPlayerState = Cast<ANWSPlayerState>(RawPlayerState);
		if (!LobbyPlayerState)
		{
			continue;
		}

		FString Name = LobbyPlayerState->GetPlayerName();
		if (Name.IsEmpty())
		{
			Name = TEXT("\u0418\u0413\u0420\u041E\u041A");
		}

		FString Line = Name;
		if (LobbyPlayerState->bIsHost)
		{
			Line += TEXT("   \u00B7   \u0425\u041E\u0421\u0422");
		}
		if (LobbyPlayerState == LocalState)
		{
			Line += TEXT("   \u00B7   \u0412\u042B");
		}
		Lines.Add(Line);
	}

	const bool bLocalHost = LocalState && LocalState->bIsHost;
	UNWSNetworkSubsystem* Net = GetNetworkSubsystem();
	if (Net)
	{
		Net->PollRelay();
	}
	const FString InternetInvite = Net ? Net->GetInternetInvite() : FString();
	const FString InternetStatus = (Net && bLocalHost) ? Net->GetInternetStatusText() : FString();
	FString Signature = FString::Printf(
		TEXT("%s|%d|%d|%d|%d"),
		*State->LobbyName,
		State->MaxPlayers,
		bLocalHost ? 1 : 0,
		State->bCountdownActive ? 1 : 0,
		State->CountdownSeconds);
	Signature += FString::Printf(TEXT("|%s|%s"), *InternetInvite, *InternetStatus);
	Signature += FString::Join(Lines, TEXT("~"));

	if (Signature == LobbyRoomSignature)
	{
		return;
	}
	LobbyRoomSignature = Signature;

	LobbyRoomWidget->UpdateRoom(
		State->LobbyName,
		State->MaxPlayers,
		Lines,
		bLocalHost,
		State->bCountdownActive,
		State->CountdownSeconds,
		InternetInvite,
		InternetStatus);
}

void ANWSPlayerController::HandleCopyInviteCode()
{
	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		const FString Invite = Net->GetInternetInvite();
		if (!Invite.IsEmpty())
		{
			FPlatformApplicationMisc::ClipboardCopy(*Invite);
			UE_LOG(LogNWS, Log, TEXT("NWS NET: Internet invite copied to clipboard (%s)."), *Invite);
		}
	}
}

void ANWSPlayerController::HandleHostStartPressed()
{
	if (LobbyRoomWidget.IsValid())
	{
		ServerRequestStartMatch();
	}
}

void ANWSPlayerController::HandleLeaveLobbyPressed()
{
	UWorld* World = GetWorld();
	if (!World || !LobbyRoomWidget.IsValid())
	{
		return;
	}

	PlayUiClickSound();

	// The listen-server host closes the lobby for everybody else.
	if (HasAuthority() && IsLocalController())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* OtherPC = It->Get();
			if (OtherPC && OtherPC != this)
			{
				OtherPC->ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("\u0425\u041E\u0421\u0422 \u0417\u0410\u041A\u0420\u042B\u041B \u041B\u041E\u0411\u0411\u0418")));
			}
		}
	}

	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		Net->DestroyLocalSession();
	}
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(LobbyRoomWidget.ToSharedRef());
	}
	LobbyRoomWidget.Reset();
	LobbyRoomSignature.Reset();
	bShowMouseCursor = true;

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Leaving lobby."));
	UGameplayStatics::OpenLevel(this, FName(MainMenuMapName));
}

void ANWSPlayerController::AnnounceProfileToServer()
{
	if (bProfileAnnounced)
	{
		return;
	}
	bProfileAnnounced = true;

	FString Nickname = (Profile && !Profile->Nickname.IsEmpty()) ? Profile->Nickname : FString(TEXT("\u0418\u0413\u0420\u041E\u041A"));
	ServerAnnounceProfile(Nickname.Left(24));
}

void ANWSPlayerController::ServerAnnounceProfile_Implementation(const FString& Nickname)
{
	ANWSPlayerState* AnnouncedState = GetPlayerState<ANWSPlayerState>();
	if (!AnnouncedState)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Profile announcement arrived without a PlayerState."));
		return;
	}

	FString CleanName = Nickname.TrimStartAndEnd().Left(24);
	if (CleanName.IsEmpty())
	{
		CleanName = TEXT("\u0418\u0413\u0420\u041E\u041A");
	}
	AnnouncedState->SetPlayerName(CleanName);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Player name registered as '%s'."), *CleanName);
}

void ANWSPlayerController::ServerRequestStartMatch_Implementation()
{
	if (ANWSLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ANWSLobbyGameMode>())
	{
		LobbyGameMode->TryStartMatch(this);
	}
}

void ANWSPlayerController::ServerLeaveLobby_Implementation()
{
	ClientReturnToMainMenuWithTextReason(FText::GetEmpty());
}

void ANWSPlayerController::ClientBeginRoleReveal_Implementation(const FString& RoleId)
{
	MultiplayerRoleId = RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase)
		? FString(TEXT("Killer"))
		: FString(TEXT("Survivor"));
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Role reveal received: '%s'."), *MultiplayerRoleId);
	ShowRoleReveal(MultiplayerRoleId);
}

void ANWSPlayerController::ShowRoleReveal(const FString& RoleId)
{
	if (RoleRevealWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(RoleRevealWidget.ToSharedRef());
		}
		RoleRevealWidget.Reset();
	}
	if (ReactionWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ReactionWidget.ToSharedRef());
		}
		ReactionWidget.Reset();
	}
	if (MatchResultWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MatchResultWidget.ToSharedRef());
		}
		MatchResultWidget.Reset();
	}

	bInGameplay = false;
	HideGameHud();
	bShowMouseCursor = false;

	TSharedRef<SNWSRoleReveal> Reveal = SNew(SNWSRoleReveal)
		.RoleId(RoleId)
		.OnComplete(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleRoleRevealComplete));
	RoleRevealWidget = Reveal;

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Reveal, 300);
	}
	else
	{
		RoleRevealWidget.Reset();
		HandleRoleRevealComplete();
		return;
	}

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Reveal);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void ANWSPlayerController::HandleRoleRevealComplete()
{
	if (!RoleRevealWidget.IsValid())
	{
		return;
	}

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(RoleRevealWidget.ToSharedRef());
	}
	RoleRevealWidget.Reset();

	bInGameplay = true;
	bShowMouseCursor = false;
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	if (GetNetMode() == NM_Standalone)
	{
		ShowGameHud();
	}
	else
	{
		ShowMultiplayerHud();
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Role reveal complete; control returned (role=%s)."), *MultiplayerRoleId);
}

namespace
{
	float NWSMatchDistXY(const FVector& A, const FVector& B)
	{
		const double DX = A.X - B.X;
		const double DY = A.Y - B.Y;
		return static_cast<float>(FMath::Sqrt(DX * DX + DY * DY));
	}

	FString NWSMatchTimerText(int32 Seconds)
	{
		Seconds = FMath::Max(0, Seconds);
		return FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60);
	}

	bool NWSAliveSurvivor(const ANWSCharacter* Character)
	{
		return Character && !Character->IsKiller() && !Character->IsDead();
	}
}

void ANWSPlayerController::ShowMultiplayerHud()
{
	if (!bInGameplay || MatchHudWidget.IsValid() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	const FString CharacterId = GetSelectedCharacterId();
	const FString CharacterName = NWSCharacters::GetCharacterDisplayName(MultiplayerRoleId, CharacterId);
	TSharedRef<SNWSMatchHud> Hud = SNew(SNWSMatchHud)
		.RoleId(MultiplayerRoleId)
		.CharacterName(CharacterName);
	MatchHudWidget = Hud;
	GEngine->GameViewport->AddViewportWidgetContent(Hud, 50);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Multiplayer HUD shown (role=%s, character=%s)."), *MultiplayerRoleId, *CharacterId);
}

void ANWSPlayerController::HideMultiplayerHud()
{
	if (MatchHudWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MatchHudWidget.ToSharedRef());
		}
		MatchHudWidget.Reset();
	}
}

void ANWSPlayerController::ShowMultiplayerResult()
{
	if (bResultShown || MatchResultWidget.IsValid() || !GetWorld())
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!State || !State->bMatchEnded)
	{
		return;
	}

	bResultShown = true;
	bInGameplay = false;
	bIsSpectating = false;
	bInteractHeld = false;
	bInteractJustPressed = false;
	bRequireInteractRelease = false;
	InteractHoldElapsed = 0.f;

	if (ReactionWidget.IsValid())
	{
		CloseReactionMinigame();
	}
	if (ACameraActor* Camera = SpectatorCamera.Get())
	{
		Camera->Destroy();
	}
	SpectatorCamera.Reset();
	SpectateTarget.Reset();

	HideGameHud();

	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	const bool bLocalDead = LocalCharacter && LocalCharacter->IsDead();
	const FString LocalRole = MultiplayerRoleId.IsEmpty() ? FString(TEXT("Survivor")) : MultiplayerRoleId;

	TSharedRef<SNWSMatchResult> Result = SNew(SNWSMatchResult)
		.WinnerTeam(State->WinnerTeam)
		.LocalRoleId(LocalRole)
		.LocalIsDead(bLocalDead)
		.EndReason(State->EndReason)
		.OnLeaveToMenu(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleResultLeaveToMenu))
		.OnUiClick(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiClickSound))
		.OnUiHover(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::PlayUiHoverSound));
	MatchResultWidget = Result;

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Result, 280);
	}

	bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Result);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Match result shown (winner=%s, reason=%s, local=%s, dead=%d)."),
		*State->WinnerTeam, *State->EndReason, *LocalRole, bLocalDead ? 1 : 0);
}

void ANWSPlayerController::HandleResultLeaveToMenu()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	PlayUiClickSound();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Leaving multiplayer match to main menu."));

	// ClientTravel can reuse this PlayerController, so an overlay left attached
	// here would survive above the main menu. Remove it explicitly first.
	if (MatchResultWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MatchResultWidget.ToSharedRef());
		}
		MatchResultWidget.Reset();
	}
	bResultShown = false;

	if (HasAuthority() && IsLocalController())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* OtherPC = It->Get();
			if (OtherPC && OtherPC != this)
			{
				OtherPC->ClientReturnToMainMenuWithTextReason(FText::GetEmpty());
			}
		}
	}

	if (UNWSNetworkSubsystem* Net = GetNetworkSubsystem())
	{
		Net->DestroyLocalSession();
	}
	UGameplayStatics::OpenLevel(this, FName(MainMenuMapName));
}

void ANWSPlayerController::TickMultiplayerMatch(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ANWSMultiplayerGameState* State = World->GetGameState<ANWSMultiplayerGameState>();
	if (!State)
	{
		return;
	}

	if (State->bMatchEnded)
	{
		ShowMultiplayerResult();
		return;
	}
	if (bResultShown)
	{
		return;
	}

	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!LocalCharacter)
	{
		return;
	}

	// Sync held state with the real key in case the UI-only minigame or another
	// modal consumed the key-up event.
	if (bInteractHeld && !IsInputKeyDown(EKeys::E))
	{
		bInteractHeld = false;
		bInteractJustPressed = false;
		InteractHoldElapsed = 0.f;
	}
	if (bRequireInteractRelease && !IsInputKeyDown(EKeys::E))
	{
		bRequireInteractRelease = false;
	}

	if (LocalCharacter->IsDead() && !bIsSpectating)
	{
		BeginSpectating();
	}
	if (bIsSpectating)
	{
		UpdateSpectatorTarget(false);
	}

	FString ObjectiveLine;
	FString StatsLine;
	FString PromptLine;
	float Progress = 0.f;
	bool bShowProgress = false;
	bool bShadowActive = false;

	if (LocalCharacter->IsKiller())
	{
		ObjectiveLine = TEXT("\u0426\u0415\u041B\u042C: \u0423\u0411\u0415\u0419\u0422\u0415 \u0412\u0421\u0415\u0425 \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0425 \u0414\u041E \u041F\u0420\u0418\u0411\u042B\u0422\u0418\u042F \u041F\u041E\u041B\u0418\u0426\u0418\u0418");
		if (State->bPoliceTimerActive)
		{
			StatsLine = FString::Printf(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0425 \u0412 \u0416\u0418\u0412\u042B\u0425: %d   \u00B7   \u041F\u041E\u041B\u0418\u0426\u0418\u042F \u0427\u0415\u0420\u0415\u0417 %s"),
				State->AliveSurvivors, *NWSMatchTimerText(State->PoliceSecondsRemaining));
		}
		else
		{
			StatsLine = FString::Printf(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0425 \u0412 \u0416\u0418\u0412\u042B\u0425: %d   \u00B7   \u0414\u0415\u0422\u0410\u041B\u0415\u0419 \u0417\u0410\u0413\u0420\u0423\u0416\u0415\u041D\u041E: %d / 6"),
				State->AliveSurvivors, State->PartsLoaded);
		}

		bShadowActive = LocalCharacter->IsInShadowMode();
		if (LocalCharacter->IsStunned())
		{
			PromptLine = TEXT("\u0421\u0422\u0410\u041D! \u0412\u042B \u041D\u0415 \u041C\u041E\u0416\u0415\u0422\u0415 \u0414\u0412\u0418\u0413\u0410\u0422\u042C\u0421\u042F \u0418 \u0410\u0422\u0410\u041A\u041E\u0412\u0410\u0422\u042C");
		}
		else if (bShadowActive)
		{
			PromptLine = TEXT("\u0420\u0415\u0416\u0418\u041C \u0422\u0415\u041D\u0418 \u0410\u041A\u0422\u0418\u0412\u0415\u041D   \u00B7   Q \u2014 \u0412\u042B\u0419\u0422\u0418   \u00B7   \u0410\u0422\u0410\u041A\u0410 \u041D\u0415\u0414\u041E\u0421\u0422\u0423\u041F\u041D\u0410");
		}
		else if (LocalCharacter->IsInShadowLight())
		{
			PromptLine = TEXT("\u0412\u042B \u0412 \u0417\u041E\u041D\u0415 \u0421\u0412\u0415\u0422\u0410 \u2014 \u0412 \u0420\u0415\u0416\u0418\u041C \u0422\u0415\u041D\u0418 \u041D\u0415\u041B\u042C\u0417\u042F");
		}
		else if (LocalCharacter->IsBeingWatched())
		{
			PromptLine = TEXT("\u041D\u0410 \u0412\u0410\u0421 \u0421\u041C\u041E\u0422\u0420\u042F\u0422 \u2014 \u0412 \u0420\u0415\u0416\u0418\u041C \u0422\u0415\u041D\u0418 \u041D\u0415\u041B\u042C\u0417\u042F");
		}
		else
		{
			PromptLine = TEXT("Q \u2014 \u0420\u0415\u0416\u0418\u041C \u0422\u0415\u041D\u0418   \u00B7   \u041B\u041A\u041C \u2014 \u0423\u0414\u0410\u0420 \u041D\u041E\u0416\u041E\u041C");
		}
	}
	else if (LocalCharacter->IsDead())
	{
		ObjectiveLine = TEXT("\u0412\u042B \u041F\u041E\u0413\u0418\u0411\u041B\u0418");
		FString TargetName = TEXT("\u2014");
		if (SpectateTarget.IsValid())
		{
			if (ANWSPlayerState* TargetState = SpectateTarget->GetPlayerState<ANWSPlayerState>())
			{
				TargetName = TargetState->GetPlayerName();
				if (TargetName.IsEmpty())
				{
					TargetName = TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419");
				}
			}
		}
		StatsLine = FString::Printf(TEXT("\u041D\u0410\u0411\u041B\u042E\u0414\u0415\u041D\u0418\u0415: %s   \u00B7   \u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0425 \u0412 \u0416\u0418\u0412\u042B\u0425: %d / %d"),
			*TargetName, State->AliveSurvivors, State->TotalSurvivors);
		if (State->bPoliceTimerActive)
		{
			StatsLine += FString::Printf(TEXT("   \u00B7   \u041F\u041E\u041B\u0418\u0426\u0418\u042F \u0427\u0415\u0420\u0415\u0417 %s"), *NWSMatchTimerText(State->PoliceSecondsRemaining));
		}
		PromptLine = bIsSpectating ? TEXT("\u2190 \u2192 \u2014 \u0421\u041C\u0415\u041D\u0418\u0422\u042C \u0412\u042B\u0416\u0418\u0412\u0428\u0415\u0413\u041E") : FString();
	}
	else
	{
		if (State->bPoliceTimerActive)
		{
			ObjectiveLine = TEXT("\u041F\u041E\u041B\u0418\u0426\u0418\u042F \u0412 \u041F\u0423\u0422\u0418 \u2014 \u0414\u0415\u0420\u0416\u0418\u0422\u0415\u0421\u042C \u0414\u041E \u041A\u041E\u041D\u0426\u0410 \u041E\u0422\u0421\u0427\u0401\u0422\u0410!");
		}
		else if (State->bPoliceCalled)
		{
			ObjectiveLine = TEXT("\u0412\u042B\u0417\u041E\u0412 \u041F\u041E\u041B\u0418\u0426\u0418\u0418 \u041F\u0420\u0418\u041D\u042F\u0422...");
		}
		else if (State->bPanelRepaired)
		{
			ObjectiveLine = TEXT("\u0429\u0418\u0422\u041E\u041A \u041F\u041E\u0427\u0418\u041D\u0415\u041D \u2014 \u0417\u0410\u0416\u041C\u0418\u0422\u0415 E, \u0427\u0422\u041E\u0411\u042B \u0412\u042B\u0417\u0412\u0410\u0422\u042C \u041F\u041E\u041B\u0418\u0426\u0418\u042E");
		}
		else if (State->PartsLoaded >= 6)
		{
			ObjectiveLine = TEXT("\u0429\u0418\u0422\u041E\u041A \u0413\u041E\u0422\u041E\u0412 \u041A \u041F\u041E\u0427\u0418\u041D\u041A\u0415 \u2014 \u0417\u0410\u0416\u041C\u0418\u0422\u0415 E \u0420\u042F\u0414\u041E\u041C \u0421 \u041D\u0418\u041C");
		}
		else
		{
			ObjectiveLine = TEXT("\u0421\u041E\u0411\u0415\u0420\u0418\u0422\u0415 6 \u0414\u0415\u0422\u0410\u041B\u0415\u0419 \u0418 \u0417\u0410\u0413\u0420\u0423\u0417\u0418\u0422\u0415 \u0418\u0425 \u0412 \u0422\u0415\u041B\u0415\u0424\u041E\u041D\u041D\u042B\u0419 \u0429\u0418\u0422\u041E\u041A");
		}

		StatsLine = FString::Printf(
			TEXT("\u0421\u041E\u0411\u0420\u0410\u041D\u041E: %d / 6   \u00B7   \u0417\u0410\u0413\u0420\u0423\u0416\u0415\u041D\u041E: %d / 6   \u00B7   \u0417\u0414\u041E\u0420\u041E\u0412\u042C\u0415: %d / 15%s"),
			State->PartsCollected, State->PartsLoaded, LocalCharacter->GetHealth(),
			LocalCharacter->IsSlowed() ? TEXT("   \u00B7   \u0417\u0410\u041C\u0415\u0414\u041B\u0415\u041D\u0418\u0415") : TEXT(""));
		if (State->bPoliceTimerActive)
		{
			StatsLine += FString::Printf(TEXT("   \u00B7   \u041F\u041E\u041B\u0418\u0426\u0418\u042F \u0427\u0415\u0420\u0415\u0417 %s"), *NWSMatchTimerText(State->PoliceSecondsRemaining));
		}

		if (!bIsSpectating && !ReactionWidget.IsValid() && !bRequireInteractRelease)
		{
			ANWSPartPickup* NearestPart = nullptr;
			float BestPartDistance = 240.f;
			for (TActorIterator<ANWSPartPickup> It(World); It; ++It)
			{
				const float Distance = NWSMatchDistXY(It->GetActorLocation(), LocalCharacter->GetActorLocation());
				if (Distance < BestPartDistance)
				{
					BestPartDistance = Distance;
					NearestPart = *It;
				}
			}

			ANWSPhonePanel* Panel = State->PhonePanel;
			const bool bPanelNear = Panel && NWSMatchDistXY(Panel->GetActorLocation(), LocalCharacter->GetActorLocation()) <= 330.f;

			if (NearestPart)
			{
				PromptLine = TEXT("E \u2014 \u041F\u041E\u0414\u041D\u042F\u0422\u042C \u0414\u0415\u0422\u0410\u041B\u042C");
				InteractHoldElapsed = 0.f;
				if (bInteractJustPressed)
				{
					ServerCollectPart(NearestPart);
					bInteractJustPressed = false;
				}
			}
			else if (bPanelNear)
			{
				if (State->PartsLoaded < 6)
				{
					InteractHoldElapsed = 0.f;
					if (State->PartsCollected > State->PartsLoaded)
					{
						PromptLine = TEXT("E \u2014 \u0417\u0410\u0413\u0420\u0423\u0417\u0418\u0422\u042C \u0414\u0415\u0422\u0410\u041B\u042C \u0412 \u0429\u0418\u0422\u041E\u041A");
						if (bInteractJustPressed)
						{
							ServerLoadPart();
							bInteractJustPressed = false;
						}
					}
					else if (State->PartsCollected >= 6)
					{
						PromptLine = TEXT("\u0412\u0421\u0415 \u0414\u0415\u0422\u0410\u041B\u0418 \u0417\u0410\u0413\u0420\u0423\u0416\u0415\u041D\u042B \u2014 \u0417\u0410\u0416\u041C\u0418\u0422\u0415 E \u0414\u041B\u042F \u041F\u041E\u0427\u0418\u041D\u041A\u0418");
					}
					else
					{
						PromptLine = FString::Printf(TEXT("\u0421\u041E\u0411\u0415\u0420\u0418\u0422\u0415 \u0414\u0415\u0422\u0410\u041B\u0418: %d / 6"), State->PartsCollected);
					}
				}
				else if (!State->bPanelRepaired)
				{
					const float Duration = 1.4f;
					PromptLine = TEXT("\u0417\u0410\u0416\u041C\u0418 E \u2014 \u041D\u0410\u0427\u0410\u0422\u042C \u041C\u0418\u041D\u0418-\u0418\u0413\u0420\u0423 \u041F\u041E\u0427\u0418\u041D\u041A\u0418");
					bShowProgress = true;
					if (bInteractHeld)
					{
						InteractHoldElapsed += DeltaSeconds;
						if (InteractHoldElapsed >= Duration)
						{
							InteractHoldElapsed = 0.f;
							bInteractHeld = false;
							bInteractJustPressed = false;
							bRequireInteractRelease = true;
							OpenReactionMinigame();
						}
					}
					else
					{
						InteractHoldElapsed = 0.f;
					}
					Progress = FMath::Clamp(InteractHoldElapsed / Duration, 0.f, 1.f);
				}
				else if (!State->bPoliceCalled)
				{
					const float Duration = 2.0f;
					PromptLine = TEXT("\u0417\u0410\u0416\u041C\u0418 E \u2014 \u0412\u042B\u0417\u0412\u0410\u0422\u042C \u041F\u041E\u041B\u0418\u0426\u0418\u042E");
					bShowProgress = true;
					if (bInteractHeld)
					{
						InteractHoldElapsed += DeltaSeconds;
						if (InteractHoldElapsed >= Duration)
						{
							InteractHoldElapsed = 0.f;
							bInteractHeld = false;
							bInteractJustPressed = false;
							bRequireInteractRelease = true;
							ServerCallPolice();
						}
					}
					else
					{
						InteractHoldElapsed = 0.f;
					}
					Progress = FMath::Clamp(InteractHoldElapsed / Duration, 0.f, 1.f);
				}
				else
				{
					InteractHoldElapsed = 0.f;
					PromptLine = TEXT("\u041F\u041E\u041B\u0418\u0426\u0418\u042F \u0423\u0416\u0415 \u0412\u042B\u0417\u0412\u0410\u041D\u0410. \u041E\u0421\u0422\u0410\u0412\u0410\u0419\u0422\u0415\u0421\u042C \u0416\u0418\u0412\u042B.");
				}
			}
			else
			{
				InteractHoldElapsed = 0.f;
				if (State->PartsLoaded >= 6 && !State->bPanelRepaired)
				{
					PromptLine = TEXT("\u041D\u0410\u0419\u0414\u0418\u0422\u0415 \u0422\u0415\u041B\u0415\u0424\u041E\u041D\u041D\u042B\u0419 \u0429\u0418\u0422\u041E\u041A \u0418 \u0417\u0410\u0416\u041C\u0418\u0422\u0415 E \u0420\u042F\u0414\u041E\u041C \u0421 \u041D\u0418\u041C");
				}
				else if (State->PartsCollected > State->PartsLoaded)
				{
					PromptLine = TEXT("\u041D\u0410\u0419\u0414\u0418\u0422\u0415 \u0422\u0415\u041B\u0415\u0424\u041E\u041D\u041D\u042B\u0419 \u0429\u0418\u0422\u041E\u041A: \u041A\u0420\u0410\u0421\u041D\u042B\u0419 \u0421\u0418\u0413\u041D\u0410\u041B \u0412 \u0426\u0415\u041D\u0422\u0420\u0415 \u0410\u0420\u0415\u041D\u042B");
				}
				else if (State->bPanelRepaired && !State->bPoliceCalled)
				{
					PromptLine = TEXT("\u0412\u0415\u0420\u041D\u0418\u0422\u0415\u0421\u042C \u041A \u0429\u0418\u0422\u041A\u0423 \u0418 \u0417\u0410\u0416\u041C\u0418\u0422\u0415 E \u2014 \u0412\u042B\u0417\u0412\u0410\u0422\u042C \u041F\u041E\u041B\u0418\u0426\u0418\u042E");
				}
			}
		}
		else if (ReactionWidget.IsValid())
		{
			PromptLine = TEXT("\u041F\u041E\u0427\u0418\u041D\u041A\u0410 \u0429\u0418\u0422\u041A\u0410: \u041D\u0410\u0416\u041C\u0418\u0422\u0415 \u041F\u0420\u041E\u0411\u0415\u041B, \u041A\u041E\u0413\u0414\u0410 \u041F\u041E\u042F\u0412\u0418\u0422\u0421\u042F \u0421\u0418\u0413\u041D\u0410\u041B");
		}
	}

	if (MatchHudWidget.IsValid())
	{
		MatchHudWidget->UpdateMatchStatus(
			ObjectiveLine, StatsLine, PromptLine, Progress, bShowProgress, bShadowActive);
	}

	bInteractJustPressed = false;
}

void ANWSPlayerController::OpenReactionMinigame()
{
	if (ReactionWidget.IsValid() || !bInGameplay)
	{
		return;
	}

	TSharedRef<SNWSReactionMinigame> Widget = SNew(SNWSReactionMinigame)
		.OnSuccess(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleReactionSuccess))
		.OnFail(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleReactionFail))
		.OnCancel(FSimpleDelegate::CreateUObject(this, &ANWSPlayerController::HandleReactionCancel));
	ReactionWidget = Widget;

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->AddViewportWidgetContent(Widget, 240);
	}

	bShowMouseCursor = false;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Panel repair reaction minigame opened."));
}

void ANWSPlayerController::CloseReactionMinigame()
{
	if (ReactionWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ReactionWidget.ToSharedRef());
		}
		ReactionWidget.Reset();
	}

	if (bInGameplay && !bIsSpectating)
	{
		bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
	}

	bInteractHeld = false;
	bInteractJustPressed = false;
	InteractHoldElapsed = 0.f;
	bRequireInteractRelease = true;
}

void ANWSPlayerController::HandleReactionSuccess()
{
	CloseReactionMinigame();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Reaction minigame solved on the client; requesting server repair."));
	ServerPanelReactionSucceeded();
}

void ANWSPlayerController::HandleReactionFail()
{
	CloseReactionMinigame();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Reaction minigame failed."));
}

void ANWSPlayerController::HandleReactionCancel()
{
	CloseReactionMinigame();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Reaction minigame cancelled."));
}

void ANWSPlayerController::HandleInteractPressed()
{
	bRequireInteractRelease = false;
	bInteractHeld = true;
	bInteractJustPressed = true;
	InteractHoldElapsed = 0.f;
}

void ANWSPlayerController::HandleInteractReleased()
{
	bInteractHeld = false;
	bInteractJustPressed = false;
	InteractHoldElapsed = 0.f;
}

void ANWSPlayerController::ServerCollectPart_Implementation(ANWSPartPickup* Part)
{
	if (!HasAuthority() || !IsValid(Part) || !GetWorld())
	{
		return;
	}
	ANWSCharacter* InteractCharacter = Cast<ANWSCharacter>(GetPawn());
	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!InteractCharacter || InteractCharacter->IsKiller() || InteractCharacter->IsDead() || !State || State->bMatchEnded)
	{
		return;
	}
	if (NWSMatchDistXY(Part->GetActorLocation(), InteractCharacter->GetActorLocation()) > 260.f)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Rejected part pickup (too far)."));
		return;
	}
	if (State->PartsCollected >= 6)
	{
		return;
	}

	State->PartsCollected = FMath::Min(6, State->PartsCollected + 1);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Part collected (%d/6) by %s."), State->PartsCollected, *InteractCharacter->GetName());
	Part->Destroy();
}

void ANWSPlayerController::ServerLoadPart_Implementation()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	ANWSCharacter* InteractCharacter = Cast<ANWSCharacter>(GetPawn());
	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!InteractCharacter || InteractCharacter->IsKiller() || InteractCharacter->IsDead() || !State || State->bMatchEnded || State->bPanelRepaired)
	{
		return;
	}
	ANWSPhonePanel* Panel = State->PhonePanel;
	if (!Panel || NWSMatchDistXY(Panel->GetActorLocation(), InteractCharacter->GetActorLocation()) > 360.f)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Rejected part load (not at the phone panel)."));
		return;
	}
	if (State->PartsLoaded >= 6 || State->PartsCollected <= State->PartsLoaded)
	{
		return;
	}

	State->PartsLoaded = FMath::Min(6, State->PartsLoaded + 1);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Part loaded into panel (%d/6)."), State->PartsLoaded);
}

void ANWSPlayerController::ServerPanelReactionSucceeded_Implementation()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	ANWSCharacter* InteractCharacter = Cast<ANWSCharacter>(GetPawn());
	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!InteractCharacter || InteractCharacter->IsKiller() || InteractCharacter->IsDead() || !State || State->bMatchEnded || State->bPanelRepaired)
	{
		return;
	}
	ANWSPhonePanel* Panel = State->PhonePanel;
	if (!Panel || State->PartsLoaded < 6 || NWSMatchDistXY(Panel->GetActorLocation(), InteractCharacter->GetActorLocation()) > 380.f)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Rejected panel repair completion."));
		return;
	}

	State->bPanelRepaired = true;
	UE_LOG(LogNWS, Log, TEXT("NWS NET: The phone panel is repaired."));
}

void ANWSPlayerController::ServerCallPolice_Implementation()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	ANWSCharacter* InteractCharacter = Cast<ANWSCharacter>(GetPawn());
	ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	if (!InteractCharacter || InteractCharacter->IsKiller() || InteractCharacter->IsDead() || !State || State->bMatchEnded || !State->bPanelRepaired || State->bPoliceCalled)
	{
		return;
	}
	ANWSPhonePanel* Panel = State->PhonePanel;
	if (!Panel || NWSMatchDistXY(Panel->GetActorLocation(), InteractCharacter->GetActorLocation()) > 380.f)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Rejected police call (not at the phone panel)."));
		return;
	}

	State->bPoliceCalled = true;
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Police has been called; starting the five-minute countdown."));
}

void ANWSPlayerController::BeginSpectating()
{
	if (bIsSpectating)
	{
		return;
	}
	if (ReactionWidget.IsValid())
	{
		CloseReactionMinigame();
	}

	bIsSpectating = true;
	bInteractHeld = false;
	bInteractJustPressed = false;
	InteractHoldElapsed = 0.f;
	bRequireInteractRelease = true;
	bShowMouseCursor = false;
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);

	if (!SpectatorCamera.IsValid())
	{
		UWorld* World = GetWorld();
		if (World)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACameraActor* Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
			if (Camera)
			{
				Camera->SetReplicates(false);
				Camera->GetCameraComponent()->SetFieldOfView(90.f);
				SpectatorCamera = Camera;
				SetViewTargetWithBlend(Camera, 0.25f);
			}
		}
	}

	UpdateSpectatorTarget(true);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Local survivor died; spectator view enabled."));
}

void ANWSPlayerController::UpdateSpectatorTarget(bool bForceFirst)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<ANWSCharacter*> AliveSurvivors;
	for (TActorIterator<ANWSCharacter> It(World); It; ++It)
	{
		if (NWSAliveSurvivor(*It))
		{
			AliveSurvivors.Add(*It);
		}
	}
	if (AliveSurvivors.Num() == 0)
	{
		SpectateTarget.Reset();
		return;
	}

	ANWSCharacter* Current = SpectateTarget.Get();
	if (!bForceFirst && Current && AliveSurvivors.Contains(Current))
	{
		// keep the current target; just keep the local camera following it
	}
	else
	{
		int32 NextIndex = 0;
		if (Current)
		{
			const int32 CurrentIndex = AliveSurvivors.IndexOfByKey(Current);
			NextIndex = CurrentIndex >= 0 ? (CurrentIndex + 1) % AliveSurvivors.Num() : 0;
		}
		SpectateTarget = AliveSurvivors[NextIndex];
	}

	if (ACameraActor* Camera = SpectatorCamera.Get())
	{
		if (ANWSCharacter* Target = SpectateTarget.Get())
		{
			const FVector TargetLocation = Target->GetActorLocation();
			const FVector Forward = Target->GetActorForwardVector();
			const FVector CameraLocation = TargetLocation - Forward * 360.f + FVector(0.f, 0.f, 185.f);
			const FRotator CameraRotation = (TargetLocation + FVector(0.f, 0.f, 25.f) - CameraLocation).Rotation();
			Camera->SetActorLocationAndRotation(CameraLocation, CameraRotation);
		}
	}
}

void ANWSPlayerController::SwitchSpectator(int32 Direction)
{
	if (!bIsSpectating || !GetWorld())
	{
		return;
	}

	TArray<ANWSCharacter*> AliveSurvivors;
	for (TActorIterator<ANWSCharacter> It(GetWorld()); It; ++It)
	{
		if (NWSAliveSurvivor(*It))
		{
			AliveSurvivors.Add(*It);
		}
	}
	if (AliveSurvivors.Num() == 0)
	{
		SpectateTarget.Reset();
		return;
	}

	const int32 CurrentIndex = AliveSurvivors.IndexOfByKey(SpectateTarget.Get());
	int32 NextIndex = CurrentIndex >= 0 ? CurrentIndex + Direction : 0;
	NextIndex = (NextIndex % AliveSurvivors.Num() + AliveSurvivors.Num()) % AliveSurvivors.Num();
	SpectateTarget = AliveSurvivors[NextIndex];
	UpdateSpectatorTarget(true);
}

void ANWSPlayerController::SpectateNext()
{
	SwitchSpectator(1);
}

void ANWSPlayerController::SpectatePrevious()
{
	SwitchSpectator(-1);
}

void ANWSPlayerController::DebugTeleportLocal(ANWSCharacter* LocalCharacter, const FVector& Location)
{
	if (!LocalCharacter || !HasAuthority() && !LocalCharacter->IsLocallyControlled())
	{
		return;
	}
	LocalCharacter->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	ServerDebugTeleportSelf(Location);
}

void ANWSPlayerController::DebugTeleportToPart()
{
	UWorld* World = GetWorld();
	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!World || !LocalCharacter || LocalCharacter->IsKiller() || LocalCharacter->IsDead())
	{
		return;
	}
	ANWSPartPickup* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ANWSPartPickup> It(World); It; ++It)
	{
		const float Distance = NWSMatchDistXY(It->GetActorLocation(), LocalCharacter->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	if (Best)
	{
		FVector Location = Best->GetActorLocation();
		Location.Z = LocalCharacter->GetActorLocation().Z;
		DebugTeleportLocal(LocalCharacter, Location);
		UE_LOG(LogNWS, Log, TEXT("NWS DEV: Teleported to nearest uncollected part."));
	}
}

void ANWSPlayerController::DebugTeleportToPanel()
{
	UWorld* World = GetWorld();
	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	ANWSMultiplayerGameState* State = World ? World->GetGameState<ANWSMultiplayerGameState>() : nullptr;
	if (!State || !LocalCharacter || LocalCharacter->IsKiller() || LocalCharacter->IsDead() || !State->PhonePanel)
	{
		return;
	}
	FVector Location = State->PhonePanel->GetActorLocation();
	Location.Z = LocalCharacter->GetActorLocation().Z;
	DebugTeleportLocal(LocalCharacter, Location);
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: Teleported to the phone panel."));
}

void ANWSPlayerController::DebugGiveAllParts()
{
	ServerDebugGiveAllParts();
}

void ANWSPlayerController::DebugRepairPanel()
{
	ServerDebugRepairPanel();
}

void ANWSPlayerController::DebugCallPolice()
{
	ServerDebugCallPolice();
}

void ANWSPlayerController::DebugDamageSurvivors()
{
	ServerDebugDamageSurvivors();
}

void ANWSPlayerController::DebugTeleportToEnemy()
{
	UWorld* World = GetWorld();
	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!World || !LocalCharacter || LocalCharacter->IsDead())
	{
		return;
	}
	ANWSCharacter* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ANWSCharacter> It(World); It; ++It)
	{
		ANWSCharacter* Other = *It;
		if (Other == LocalCharacter || Other->IsDead() || Other->IsKiller() == LocalCharacter->IsKiller())
		{
			continue;
		}
		const float Distance = NWSMatchDistXY(Other->GetActorLocation(), LocalCharacter->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Other;
		}
	}
	if (Best)
	{
		const FVector Location = Best->GetActorLocation() - Best->GetActorForwardVector() * 150.f + FVector(0.f, 0.f, 2.f);
		DebugTeleportLocal(LocalCharacter, Location);
		UE_LOG(LogNWS, Log, TEXT("NWS DEV: Teleported next to the enemy (%.0fcm)."), BestDistance);
	}
}

void ANWSPlayerController::DebugAimAtEnemy()
{
	UWorld* World = GetWorld();
	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!World || !LocalCharacter)
	{
		return;
	}
	ANWSCharacter* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ANWSCharacter> It(World); It; ++It)
	{
		ANWSCharacter* Other = *It;
		if (Other == LocalCharacter || Other->IsDead() || Other->IsKiller() == LocalCharacter->IsKiller())
		{
			continue;
		}
		const float Distance = NWSMatchDistXY(Other->GetActorLocation(), LocalCharacter->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Other;
		}
	}
	if (Best)
	{
		const FVector Delta = Best->GetActorLocation() - LocalCharacter->GetActorLocation();
		SetControlRotation(Delta.Rotation());
		UE_LOG(LogNWS, Log, TEXT("NWS DEV: Aimed at %s."), *Best->GetName());
	}
}

void ANWSPlayerController::DebugTeleportKillerToLight()
{
	ANWSCharacter* LocalCharacter = Cast<ANWSCharacter>(GetPawn());
	if (!LocalCharacter || !LocalCharacter->IsKiller())
	{
		return;
	}
	const FVector ZoneCenter = NWSShadow::GetLightZones()[0].Center;
	FVector Location = LocalCharacter->GetActorLocation();
	Location.X = ZoneCenter.X + 150.f;
	Location.Y = ZoneCenter.Y;
	DebugTeleportLocal(LocalCharacter, Location);
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: Teleported Sarmat into the first lamp light zone."));
}

void ANWSPlayerController::DebugFinishPoliceTimer()
{
	ServerDebugFinishPoliceTimer();
}

void ANWSPlayerController::ServerDebugFinishPoliceTimer_Implementation()
{
	if (ANWSMultiplayerGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ANWSMultiplayerGameMode>() : nullptr)
	{
		GameMode->DebugExpirePoliceTimer();
	}
}

void ANWSPlayerController::ServerDebugTeleportSelf_Implementation(FVector Location)
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	ANWSCharacter* TeleportCharacter = Cast<ANWSCharacter>(GetPawn());
	if (TeleportCharacter)
	{
		TeleportCharacter->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ANWSPlayerController::ServerDebugGiveAllParts_Implementation()
{
	ANWSMultiplayerGameState* State = GetWorld() ? GetWorld()->GetGameState<ANWSMultiplayerGameState>() : nullptr;
	if (!HasAuthority() || !State)
	{
		return;
	}
	State->PartsCollected = 6;
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: PartsCollected set to 6."));
}

void ANWSPlayerController::ServerDebugRepairPanel_Implementation()
{
	ANWSMultiplayerGameState* State = GetWorld() ? GetWorld()->GetGameState<ANWSMultiplayerGameState>() : nullptr;
	if (!HasAuthority() || !State)
	{
		return;
	}
	State->PartsLoaded = 6;
	State->bPanelRepaired = true;
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: phone panel force-repaired."));
}

void ANWSPlayerController::ServerDebugCallPolice_Implementation()
{
	ANWSMultiplayerGameState* State = GetWorld() ? GetWorld()->GetGameState<ANWSMultiplayerGameState>() : nullptr;
	if (!HasAuthority() || !State)
	{
		return;
	}
	State->bPanelRepaired = true;
	State->bPoliceCalled = true;
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: Police forced to be called."));
}

void ANWSPlayerController::ServerDebugDamageSurvivors_Implementation()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	for (TActorIterator<ANWSCharacter> It(GetWorld()); It; ++It)
	{
		ANWSCharacter* Survivor = *It;
		if (Survivor && !Survivor->IsKiller() && !Survivor->IsDead())
		{
			for (int32 Hit = 0; Hit < 15 && !Survivor->IsDead(); ++Hit)
			{
				Survivor->ApplyKnifeHit(nullptr);
			}
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: All living survivors were killed."));
}
