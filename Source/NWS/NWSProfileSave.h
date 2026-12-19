#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "NWSProfileSave.generated.h"

/**
 * Local player profile. Stored in Saved/SaveGames/NWSProfile.sav.
 * Contains the in-game nickname, its colour and the linked GameJolt account.
 */
UCLASS()
class NWS_API UNWSProfileSave : public USaveGame
{
	GENERATED_BODY()

public:
	UNWSProfileSave();

	static FString GetDefaultNickname()
	{
		return FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"));
	}

	UPROPERTY()
	FString Nickname;

	UPROPERTY()
	FLinearColor NicknameColor;

	UPROPERTY()
	FString GameJoltUsername;

	UPROPERTY()
	FString GameJoltDisplayName;

	UPROPERTY()
	FString GameJoltUserId;

	/** Needed for re-authentication and for the future launcher/multiplayer layer. */
	UPROPERTY()
	FString GameJoltToken;

	UPROPERTY()
	bool bGameJoltVerified = false;

	/** ID of the last survivor chosen on the role/character screen (for example "Alina"). */
	UPROPERTY()
	FString SelectedSurvivor;

	/** Last chosen role: "Survivor" or "Killer". */
	UPROPERTY()
	FString SelectedRole;

	/** ID of the last chosen killer (currently always "Sarmat"). */
	UPROPERTY()
	FString SelectedKiller;
};
