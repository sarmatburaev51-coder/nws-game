#pragma once

#include "CoreMinimal.h"

/**
 * Shared character and role metadata for the menu, gameplay HUD and pause screen.
 * Display names stay here so every widget renders the same roster.
 */
namespace NWSCharacters
{
	struct FCharacterEntry
	{
		FString Id;
		FString Name;
	};

	inline const TArray<FCharacterEntry>& GetSurvivors()
	{
		static const TArray<FCharacterEntry> Survivors = {
			{ TEXT("Alina"), TEXT("\u0410\u043B\u0438\u043D\u0430") },
			{ TEXT("Sasha"), TEXT("\u0421\u0430\u0448\u0430") },
			{ TEXT("Varya"), TEXT("\u0412\u0430\u0440\u044F") },
			{ TEXT("Katya"), TEXT("\u041A\u0430\u0442\u044F") },
			{ TEXT("Dasha"), TEXT("\u0414\u0430\u0448\u0430") },
			{ TEXT("Zhenya"), TEXT("\u0416\u0435\u043D\u044F") },
			{ TEXT("Janet"), TEXT("\u0414\u0436\u0430\u043D\u0435\u0442") },
			{ TEXT("Volodya"), TEXT("\u0412\u043E\u043B\u043E\u0434\u044F") },
			{ TEXT("Damir"), TEXT("\u0414\u0430\u043C\u0438\u0440") },
		};
		return Survivors;
	}

	inline const TArray<FCharacterEntry>& GetKillers()
	{
		static const TArray<FCharacterEntry> Killers = {
			{ TEXT("Sarmat"), TEXT("\u0421\u0410\u0420\u041C\u0410\u0422") },
		};
		return Killers;
	}

	inline bool IsKillerRole(const FString& RoleId)
	{
		return RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
	}

	inline FString GetRoleDisplayName(const FString& RoleId)
	{
		return IsKillerRole(RoleId)
			? FString(TEXT("\u0423\u0411\u0418\u0419\u0426\u0410"))
			: FString(TEXT("\u0412\u042B\u0416\u0418\u0412\u0428\u0418\u0419"));
	}

	inline FString GetSurvivorName(const FString& CharacterId)
	{
		for (const FCharacterEntry& Entry : GetSurvivors())
		{
			if (Entry.Id.Equals(CharacterId, ESearchCase::IgnoreCase))
			{
				return Entry.Name;
			}
		}
		return CharacterId;
	}

	inline FString GetKillerName(const FString& CharacterId)
	{
		for (const FCharacterEntry& Entry : GetKillers())
		{
			if (Entry.Id.Equals(CharacterId, ESearchCase::IgnoreCase))
			{
				return Entry.Name;
			}
		}
		return CharacterId;
	}

	inline FString GetCharacterDisplayName(const FString& RoleId, const FString& CharacterId)
	{
		return IsKillerRole(RoleId) ? GetKillerName(CharacterId) : GetSurvivorName(CharacterId);
	}
}
