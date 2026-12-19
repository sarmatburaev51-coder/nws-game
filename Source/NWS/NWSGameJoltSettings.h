#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NWSGameJoltSettings.generated.h"

/**
 * Project Settings -> NWS - GameJolt.
 *
 * GameId and PrivateKey come from the GameJolt game dashboard
 * (Manage -> Game API). Player authorization itself uses a GameJolt username
 * and that player's Game Token, never their account password.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NWS - GameJolt"))
class NWS_API UNWSGameJoltSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNWSGameJoltSettings();

	UPROPERTY(Config, EditAnywhere, Category = "GameJolt")
	FString GameId;

	UPROPERTY(Config, EditAnywhere, Category = "GameJolt", meta = (PasswordField = true))
	FString PrivateKey;

	bool IsConfigured() const
	{
		return !GameId.TrimStartAndEnd().IsEmpty() && !PrivateKey.TrimStartAndEnd().IsEmpty();
	}

	// URLs are kept in code on purpose: Unreal's INI parser treats "//" as the
	// start of a comment, which would truncate "https://..." values in config.
	static FString GetApiBaseUrl()
	{
		return FString(TEXT("https://api.gamejolt.com/api/game/v1_2"));
	}

	static FString GetJoinUrl()
	{
		return FString(TEXT("https://gamejolt.com/join"));
	}

	static FString GetSiteUrl()
	{
		return FString(TEXT("https://gamejolt.com/games/NWS/1099762"));
	}
};
