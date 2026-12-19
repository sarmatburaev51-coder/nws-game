#pragma once

#include "CoreMinimal.h"

/**
 * Shared Sarmat shadow-mode tuning. The lit footprints correspond to the six
 * street lamps produced by ANWSGameMode::BuildArena(); radius is a readable
 * fraction (24%) of each lamp's attenuation radius.
 */
namespace NWSShadow
{
	struct FLightZone
	{
		FVector Center;
		float Radius;
	};

	inline const TArray<FLightZone>& GetLightZones()
	{
		static const TArray<FLightZone> Zones = {
			{ FVector(-1850.f, 250.f, 0.f), 1700.f * 0.24f },
			{ FVector(350.f, 900.f, 0.f), 2300.f * 0.24f },
			{ FVector(1150.f, -1300.f, 0.f), 2100.f * 0.24f },
			{ FVector(2850.f, 1650.f, 0.f), 2600.f * 0.24f },
			{ FVector(250.f, -2500.f, 0.f), 2300.f * 0.24f },
			{ FVector(3050.f, -1450.f, 0.f), 2300.f * 0.24f }
		};
		return Zones;
	}

	inline bool IsInLight(const FVector& Location)
	{
		for (const FLightZone& Zone : GetLightZones())
		{
			const float DX = Location.X - Zone.Center.X;
			const float DY = Location.Y - Zone.Center.Y;
			if (DX * DX + DY * DY <= Zone.Radius * Zone.Radius)
			{
				return true;
			}
		}
		return false;
	}

	inline const TCHAR* LightZoneName(const FVector& Location)
	{
		int32 BestIndex = INDEX_NONE;
		float BestDistanceSq = TNumericLimits<float>::Max();
		for (int32 Index = 0; Index < GetLightZones().Num(); ++Index)
		{
			const FLightZone& Zone = GetLightZones()[Index];
			const float DX = Location.X - Zone.Center.X;
			const float DY = Location.Y - Zone.Center.Y;
			const float DistanceSq = DX * DX + DY * DY;
			if (DistanceSq <= Zone.Radius * Zone.Radius && DistanceSq < BestDistanceSq)
			{
				BestDistanceSq = DistanceSq;
				BestIndex = Index;
			}
		}
		return BestIndex == INDEX_NONE ? TEXT("none") : TEXT("lamp");
	}

	constexpr float ShadowSpeedMultiplier = 1.35f;
	constexpr float LowHealthSpeedMultiplier = 0.60f;
	constexpr float KnifeRange = 230.f;
	constexpr float KnifeAimDot = 0.45f;
	constexpr float KnifeCooldown = 0.55f;
	constexpr int32 MaxSurvivorHealth = 15;
	constexpr int32 LowHealthThreshold = 5;
	constexpr float StunSeconds = 2.0f;
	constexpr float WatchRange = 2400.f;
	constexpr float WatchAimDot = 0.55f;
}
