#include "NWSStoryPlayerController.h"

#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "NWS.h"
#include "NWSStoryPawn.h"
#include "SNWSStoryPause.h"

namespace
{
	const TCHAR* StorySettingsSection = TEXT("NWS.StorySettings");
}

void ANWSStoryPlayerController::LoadStorySettings()
{
	if (GConfig)
	{
		GConfig->GetFloat(StorySettingsSection, TEXT("MouseSensitivityScale"), MouseSensitivityScale, GGameUserSettingsIni);
		GConfig->GetFloat(StorySettingsSection, TEXT("MasterVolume"), StoryMasterVolume, GGameUserSettingsIni);
		GConfig->GetFloat(StorySettingsSection, TEXT("FieldOfView"), StoryFieldOfView, GGameUserSettingsIni);
	}
	MouseSensitivityScale = FMath::Clamp(MouseSensitivityScale, 0.3f, 2.5f);
	StoryMasterVolume = FMath::Clamp(StoryMasterVolume, 0.f, 1.f);
	StoryFieldOfView = FMath::Clamp(StoryFieldOfView, 75.f, 105.f);
}

void ANWSStoryPlayerController::SaveStorySettings()
{
	if (!GConfig) { return; }
	GConfig->SetFloat(StorySettingsSection, TEXT("MouseSensitivityScale"), MouseSensitivityScale, GGameUserSettingsIni);
	GConfig->SetFloat(StorySettingsSection, TEXT("MasterVolume"), StoryMasterVolume, GGameUserSettingsIni);
	GConfig->SetFloat(StorySettingsSection, TEXT("FieldOfView"), StoryFieldOfView, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ANWSStoryPlayerController::ApplyStorySettings()
{
	if (StoryPawn)
	{
		StoryPawn->SetFirstPersonFOV(StoryFieldOfView);
	}
	FApp::SetVolumeMultiplier(FMath::Clamp(StoryMasterVolume, 0.f, 1.f));
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: settings applied: sensitivity=%.2f volume=%.2f fov=%.1f"),
		MouseSensitivityScale, StoryMasterVolume, StoryFieldOfView);
}

void ANWSStoryPlayerController::OpenStoryPause()
{
	if (bPauseMenuOpen || bReturningToMenu || bHouseTransitionRequested || !StoryPawn || !StoryHudWidget.IsValid()
		|| !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
	bPauseMenuOpen = true;
	PauseToggleGuard = 0.20f;
	bShowMouseCursor = true;

	TSharedRef<SNWSStoryPause> Menu = SNew(SNWSStoryPause)
		.Sensitivity(MouseSensitivityScale)
		.MasterVolume(StoryMasterVolume)
		.FieldOfView(StoryFieldOfView)
		.ChapterLabel(bParkMode
			? FString(TEXT("СЮЖЕТНЫЙ РЕЖИМ  /  ГЛАВА II  /  НИКОГО НЕТ."))
			: FString(TEXT("СЮЖЕТНЫЙ РЕЖИМ  /  ГЛАВА I  /  ЭТИ СНЫ")))
		.OnResume(FSimpleDelegate::CreateUObject(this, &ANWSStoryPlayerController::CloseStoryPause))
		.OnExit(FSimpleDelegate::CreateUObject(this, &ANWSStoryPlayerController::ExitStoryFromPause))
		.OnSensitivityChanged(FNWSStoryPauseFloat::CreateLambda([this](float Value)
		{
			MouseSensitivityScale = FMath::Clamp(Value, 0.3f, 2.5f);
			ApplyStorySettings();
		}))
		.OnVolumeChanged(FNWSStoryPauseFloat::CreateLambda([this](float Value)
		{
			StoryMasterVolume = FMath::Clamp(Value, 0.f, 1.f);
			ApplyStorySettings();
		}))
		.OnFovChanged(FNWSStoryPauseFloat::CreateLambda([this](float Value)
		{
			StoryFieldOfView = FMath::Clamp(Value, 75.f, 105.f);
			ApplyStorySettings();
		}));
	PauseMenuWidget = Menu;
	GEngine->GameViewport->AddViewportWidgetContent(Menu, 250);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	FSlateApplication::Get().SetKeyboardFocus(Menu, EFocusCause::SetDirectly);
	UGameplayStatics::SetGamePaused(this, true);
	if (HouseThemeAudio)
	{
		HouseThemeAudio->SetPaused(true);
	}
	if (HouseThemeDistortedAudio)
	{
		HouseThemeDistortedAudio->SetPaused(true);
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: pause menu opened."));
}

void ANWSStoryPlayerController::CloseStoryPause()
{
	if (!bPauseMenuOpen) { return; }
	bPauseMenuOpen = false;
	PauseToggleGuard = 0.20f;
	SaveStorySettings();
	if (PauseMenuWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenuWidget.ToSharedRef());
	}
	PauseMenuWidget.Reset();
	bShowMouseCursor = false;
	FInputModeGameOnly Mode;
	SetInputMode(Mode);
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	UGameplayStatics::SetGamePaused(this, false);
	if (HouseThemeAudio)
	{
		HouseThemeAudio->SetPaused(false);
	}
	if (HouseThemeDistortedAudio)
	{
		HouseThemeDistortedAudio->SetPaused(false);
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: pause menu closed."));
}

void ANWSStoryPlayerController::ExitStoryFromPause()
{
	SaveStorySettings();
	CloseStoryPause();
	ReturnToMainMenu();
}
