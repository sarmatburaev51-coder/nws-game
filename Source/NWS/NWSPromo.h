#pragma once

#include "CoreMinimal.h"

/** One promo code from the shared catalog (launcher Data/promo_codes.json). */
struct FNWSPromoDefinition
{
	FString Code;
	FString Title;
	FString Description;
	FString SuccessMessage;
	int32 Points = 0;
	bool bActive = true;
	bool bHasStartsAt = false;
	bool bHasExpiresAt = false;
	FDateTime StartsAt = FDateTime::MinValue();
	FDateTime ExpiresAt = FDateTime::MaxValue();
};

struct FNWSPromoRedemption
{
	FString Code;
	FString Title;
	int32 Points = 0;
	FString RedeemedAtUtc;
};

struct FNWSPromoWallet
{
	int32 Points = 0;
	TArray<FNWSPromoRedemption> Redeemed;
};

/**
 * Promo-code storage shared with NWS Launcher:
 *   %LOCALAPPDATA%/NWSLauncher/promo_catalog.json  — catalog cached by launcher
 *   %LOCALAPPDATA%/NWSLauncher/promo_wallet.json   — redeemed codes and points
 * The catalog may also be fetched by the launcher in the background; the game reads
 * the cached copy and falls back to the built-in codes if the file is missing.
 */
namespace NWSPromo
{
	constexpr int32 MaxCodeLength = 48;

	FString GetDirectory();
	FString GetCatalogPath();
	FString GetWalletPath();
	FString NormalizeCode(const FString& RawCode);

	FNWSPromoWallet LoadWallet();
	bool SaveWallet(const FNWSPromoWallet& Wallet);
	bool LoadCatalog(TArray<FNWSPromoDefinition>& OutCodes);

	/** Validates and activates RawCode. On success writes the shared wallet and returns the new totals. */
	bool Redeem(const FString& RawCode, FString& OutMessage, int32& OutPoints, int32& OutRedeemedCount);
}
