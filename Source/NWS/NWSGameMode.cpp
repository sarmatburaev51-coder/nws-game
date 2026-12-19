#include "NWSGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Scene.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "NWS.h"
#include "NWSCharacter.h"
#include "NWSPlayerController.h"

namespace
{
	AStaticMeshActor* SpawnMesh(
		UWorld* World,
		UStaticMesh* Mesh,
		UMaterialInterface* Material,
		const FVector& Location,
		const FVector& Scale,
		const FRotator& Rotation = FRotator::ZeroRotator,
		bool bCollision = true)
	{
		if (!World || !Mesh)
		{
			return nullptr;
		}

		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Parameters.ObjectFlags |= RF_Transient;

		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(
			AStaticMeshActor::StaticClass(), FTransform(Rotation, Location), Parameters);
		if (!Actor)
		{
			return nullptr;
		}

		UStaticMeshComponent* Component = Actor->GetStaticMeshComponent();
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetStaticMesh(Mesh);
		if (Material)
		{
			Component->SetMaterial(0, Material);
		}
		if (!bCollision)
		{
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Actor->SetActorScale3D(Scale);
		return Actor;
	}

	AStaticMeshActor* SpawnBox(
		UWorld* World,
		UStaticMesh* CubeMesh,
		UMaterialInterface* Material,
		const FVector& Center,
		const FVector& SizeCm,
		const FRotator& Rotation = FRotator::ZeroRotator,
		bool bCollision = true)
	{
		return SpawnMesh(World, CubeMesh, Material, Center, SizeCm / 100.f, Rotation, bCollision);
	}

	void SpawnLamp(
		UWorld* World,
		UStaticMesh* CubeMesh,
		UStaticMesh* CylinderMesh,
		UMaterialInterface* Metal,
		UMaterialInterface* RedGlow,
		const FVector& Base,
		float HeightCm,
		const FLinearColor& LightColor,
		float IntensityCandelas,
		float AttenuationRadius)
	{
		// Pole: the engine cylinder is 100 cm tall with a 100 cm diameter.
		SpawnMesh(World, CylinderMesh, Metal,
			FVector(Base.X, Base.Y, HeightCm * 0.5f),
			FVector(0.12f, 0.12f, HeightCm / 100.f),
			FRotator::ZeroRotator, true);

		// Lamp housing and a red glowing diffuser.
		SpawnBox(World, CubeMesh, Metal, FVector(Base.X, Base.Y, HeightCm + 8.f),
			FVector(56.f, 56.f, 16.f), FRotator::ZeroRotator, false);
		SpawnBox(World, CubeMesh, RedGlow, FVector(Base.X, Base.Y, HeightCm - 3.f),
			FVector(34.f, 34.f, 6.f), FRotator::ZeroRotator, false);

		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Parameters.ObjectFlags |= RF_Transient;

		APointLight* Light = World->SpawnActor<APointLight>(
			APointLight::StaticClass(),
			FTransform(FRotator::ZeroRotator, FVector(Base.X, Base.Y, HeightCm - 28.f)),
			Parameters);
		if (!Light)
		{
			return;
		}

		if (UPointLightComponent* PointLight = Cast<UPointLightComponent>(Light->GetLightComponent()))
		{
			PointLight->SetMobility(EComponentMobility::Movable);
			PointLight->SetIntensityUnits(ELightUnits::Candelas);
			PointLight->SetIntensity(IntensityCandelas);
			PointLight->SetLightColor(LightColor, false);
			PointLight->SetAttenuationRadius(AttenuationRadius);
			PointLight->SetSourceRadius(14.f);
			PointLight->SetSoftSourceRadius(18.f);
			PointLight->SetCastShadows(false);
			PointLight->SetVolumetricScatteringIntensity(1.8f);
		}
	}
}

ANWSGameMode::ANWSGameMode()
{
	PlayerControllerClass = ANWSPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	// No automatic pawn: the controller shows the menu and spawns the player character
	// explicitly after L_Gameplay loads.
	bStartPlayersAsSpectators = false;
}

void ANWSGameMode::BuildArena()
{
	if (bArenaBuilt || !GetWorld())
	{
		return;
	}
	bArenaBuilt = true;
	BuildArenaInWorld(GetWorld());
}

void ANWSGameMode::BuildArenaInWorld(UWorld* World)
{
	if (!World)
	{
		return;
	}

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!CubeMesh || !CylinderMesh)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS: Could not load the engine basic shapes for the arena."));
		return;
	}

	auto LoadMaterial = [](const TCHAR* ObjectPath) -> UMaterialInterface*
	{
		return LoadObject<UMaterialInterface>(nullptr, ObjectPath);
	};

	UMaterialInterface* Asphalt = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_Asphalt.M_NWS_Asphalt"));
	UMaterialInterface* Concrete = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_Concrete.M_NWS_Concrete"));
	UMaterialInterface* DarkMetal = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_DarkMetal.M_NWS_DarkMetal"));
	UMaterialInterface* Rust = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_Rust.M_NWS_Rust"));
	UMaterialInterface* Wood = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_Wood.M_NWS_Wood"));
	UMaterialInterface* RedGlow = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_RedGlow.M_NWS_RedGlow"));
	UMaterialInterface* ColdGlow = LoadMaterial(TEXT("/Game/NWS/Materials/M_NWS_ColdGlow.M_NWS_ColdGlow"));

	if (!Asphalt || !Concrete || !DarkMetal || !Rust || !Wood || !RedGlow || !ColdGlow)
	{
		UE_LOG(LogNWS, Warning,
			TEXT("NWS: One or more custom arena materials are missing. The arena will use default materials."));
	}

	// ---------------------------------------------------------------------
	// Ground and perimeter (coordinates are in centimetres).
	// ---------------------------------------------------------------------
	SpawnBox(World, CubeMesh, Asphalt, FVector(0.f, 0.f, -20.f), FVector(10400.f, 10400.f, 40.f));

	SpawnBox(World, CubeMesh, Concrete, FVector(0.f, 5100.f, 350.f), FVector(10300.f, 100.f, 700.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(0.f, -5100.f, 350.f), FVector(10300.f, 100.f, 700.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(5100.f, 0.f, 350.f), FVector(100.f, 10300.f, 700.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(-5100.f, 0.f, 350.f), FVector(100.f, 10300.f, 700.f));

	// ---------------------------------------------------------------------
	// Landmark buildings around the courtyard.
	// ---------------------------------------------------------------------

	// Warehouse on the right: 16 x 12 x 9 m.
	SpawnBox(World, CubeMesh, Concrete, FVector(1800.f, 2350.f, 450.f), FVector(1600.f, 1200.f, 900.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(1800.f, 1756.f, 916.f), FVector(1620.f, 52.f, 32.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, DarkMetal, FVector(1800.f, 1744.f, 260.f), FVector(460.f, 10.f, 500.f), FRotator::ZeroRotator, false);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const float WindowX = 1300.f + 500.f * Index;
		SpawnBox(World, CubeMesh, RedGlow, FVector(WindowX, 1744.f, 680.f),
			FVector(250.f, 8.f, 120.f), FRotator::ZeroRotator, false);
	}
	SpawnBox(World, CubeMesh, RedGlow, FVector(1800.f, 1744.f, 846.f),
		FVector(1120.f, 8.f, 10.f), FRotator::ZeroRotator, false);

	// Clinic on the left, marked by a red cross: 14 x 16 x 12 m.
	SpawnBox(World, CubeMesh, Concrete, FVector(2300.f, -2350.f, 600.f), FVector(1400.f, 1600.f, 1200.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(2300.f, -1546.f, 1216.f), FVector(1420.f, 52.f, 32.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, DarkMetal, FVector(2300.f, -1544.f, 240.f), FVector(300.f, 10.f, 480.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, RedGlow, FVector(2300.f, -1544.f, 900.f), FVector(380.f, 10.f, 90.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, RedGlow, FVector(2300.f, -1544.f, 900.f), FVector(90.f, 10.f, 380.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, ColdGlow, FVector(1850.f, -1544.f, 680.f), FVector(200.f, 8.f, 100.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, ColdGlow, FVector(2750.f, -1544.f, 680.f), FVector(200.f, 8.f, 100.f), FRotator::ZeroRotator, false);

	// Garage closing the far end of the courtyard: 9 x 23 x 6.5 m.
	SpawnBox(World, CubeMesh, Concrete, FVector(3900.f, 100.f, 325.f), FVector(900.f, 2300.f, 650.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(3444.f, 100.f, 230.f), FVector(10.f, 620.f, 460.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, RedGlow, FVector(3444.f, -650.f, 548.f), FVector(8.f, 180.f, 24.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, RedGlow, FVector(3444.f, 850.f, 548.f), FVector(8.f, 180.f, 24.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, DarkMetal, FVector(3444.f, 100.f, 660.f), FVector(40.f, 2340.f, 30.f), FRotator::ZeroRotator, false);

	// Two ruined service buildings near the outer walls.
	SpawnBox(World, CubeMesh, Concrete, FVector(1800.f, 3600.f, 300.f), FVector(1000.f, 800.f, 600.f));
	SpawnBox(World, CubeMesh, RedGlow, FVector(1800.f, 3198.f, 430.f), FVector(300.f, 8.f, 70.f), FRotator::ZeroRotator, false);
	SpawnBox(World, CubeMesh, Concrete, FVector(900.f, -3800.f, 300.f), FVector(1000.f, 800.f, 600.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(900.f, -3398.f, 200.f), FVector(260.f, 10.f, 380.f), FRotator::ZeroRotator, false);

	// ---------------------------------------------------------------------
	// Courtyard cover.
	// ---------------------------------------------------------------------
	SpawnBox(World, CubeMesh, Concrete, FVector(-200.f, 800.f, 85.f), FVector(600.f, 50.f, 170.f), FRotator(0.f, 14.f, 0.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(450.f, -950.f, 85.f), FVector(520.f, 50.f, 170.f), FRotator(0.f, -14.f, 0.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(1200.f, 900.f, 85.f), FVector(500.f, 50.f, 170.f), FRotator(0.f, 72.f, 0.f));
	SpawnBox(World, CubeMesh, Concrete, FVector(1050.f, 150.f, 260.f), FVector(140.f, 140.f, 520.f), FRotator(0.f, 12.f, 0.f));

	// Shipping containers.
	SpawnBox(World, CubeMesh, Rust, FVector(600.f, 500.f, 130.f), FVector(600.f, 250.f, 260.f), FRotator(0.f, 18.f, 0.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(150.f, 1550.f, 130.f), FVector(560.f, 240.f, 260.f), FRotator(0.f, -10.f, 0.f));
	SpawnBox(World, CubeMesh, Rust, FVector(650.f, -1250.f, 130.f), FVector(580.f, 250.f, 260.f), FRotator(0.f, 30.f, 0.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(-200.f, -1500.f, 130.f), FVector(560.f, 240.f, 260.f), FRotator(0.f, -12.f, 0.f));
	SpawnBox(World, CubeMesh, DarkMetal, FVector(2450.f, 250.f, 130.f), FVector(520.f, 240.f, 260.f), FRotator(0.f, 4.f, 0.f));

	// Wooden crates: a small stack near the start and a couple near the clinic.
	SpawnBox(World, CubeMesh, Wood, FVector(-950.f, -820.f, 55.f), FVector(110.f, 110.f, 110.f), FRotator(0.f, 12.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(-825.f, -835.f, 55.f), FVector(100.f, 100.f, 110.f), FRotator(0.f, -7.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(-890.f, -820.f, 160.f), FVector(100.f, 100.f, 100.f), FRotator(0.f, 24.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(1420.f, -1120.f, 60.f), FVector(120.f, 120.f, 120.f), FRotator(0.f, -16.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(1555.f, -1125.f, 50.f), FVector(95.f, 95.f, 100.f), FRotator(0.f, 9.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(1485.f, -1115.f, 172.f), FVector(95.f, 95.f, 105.f), FRotator(0.f, 33.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(1250.f, 1500.f, 55.f), FVector(100.f, 100.f, 110.f), FRotator(0.f, -20.f, 0.f));
	SpawnBox(World, CubeMesh, Wood, FVector(1370.f, 1490.f, 65.f), FVector(130.f, 110.f, 130.f), FRotator(0.f, 6.f, 0.f));

	// ---------------------------------------------------------------------
	// Night lighting.
	// ---------------------------------------------------------------------

	FActorSpawnParameters LightActorParameters;
	LightActorParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	LightActorParameters.ObjectFlags |= RF_Transient;

	// Sky atmosphere + low "moon" directional light for a cold night fill.
	World->SpawnActor<ASkyAtmosphere>(
		ASkyAtmosphere::StaticClass(), FTransform::Identity, LightActorParameters);

	ADirectionalLight* Moon = World->SpawnActor<ADirectionalLight>(
		ADirectionalLight::StaticClass(),
		FTransform(FRotator(-34.f, 28.f, 0.f), FVector(0.f, 0.f, 800.f)),
		LightActorParameters);
	if (Moon)
	{
		if (UDirectionalLightComponent* MoonComponent = Moon->FindComponentByClass<UDirectionalLightComponent>())
		{
			MoonComponent->SetMobility(EComponentMobility::Movable);
			MoonComponent->SetIntensity(2.4f);
			MoonComponent->SetLightColor(FLinearColor(0.48f, 0.62f, 1.0f), false);
			MoonComponent->SetAtmosphereSunLight(true);
			MoonComponent->SetCastShadows(true);
		}
	}

	ASkyLight* SkyLight = World->SpawnActor<ASkyLight>(
		ASkyLight::StaticClass(), FTransform::Identity, LightActorParameters);
	if (SkyLight)
	{
		if (USkyLightComponent* SkyComponent = SkyLight->GetLightComponent())
		{
			SkyComponent->SetMobility(EComponentMobility::Movable);
			SkyComponent->SetRealTimeCapture(true);
			SkyComponent->SetIntensity(0.80f);
			SkyComponent->SetLowerHemisphereColor(FLinearColor(0.012f, 0.014f, 0.02f, 1.0f));
			SkyComponent->RecaptureSky();
		}
	}

	AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
		AExponentialHeightFog::StaticClass(),
		FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 80.f)),
		LightActorParameters);
	if (Fog)
	{
		if (UExponentialHeightFogComponent* FogComponent = Fog->GetComponent())
		{
			FogComponent->SetMobility(EComponentMobility::Movable);
			FogComponent->SetFogDensity(0.032f);
			FogComponent->SetFogHeightFalloff(0.08f);
			FogComponent->SetFogMaxOpacity(0.85f);
			FogComponent->SetStartDistance(400.f);
			FogComponent->SetFogInscatteringColor(FLinearColor(0.004f, 0.006f, 0.012f, 1.0f));
		}
	}

	// A light cinematic grade: a soft vignette, modest bloom and fine grain.
	APostProcessVolume* PostProcess = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(), FTransform::Identity, LightActorParameters);
	if (PostProcess)
	{
		PostProcess->bUnbound = true;
		PostProcess->Priority = 1.f;

		FPostProcessSettings& Settings = PostProcess->Settings;
		Settings.bOverride_VignetteIntensity = true;
		Settings.VignetteIntensity = 0.55f;
		Settings.bOverride_BloomIntensity = true;
		Settings.BloomIntensity = 0.85f;
		Settings.bOverride_SceneFringeIntensity = true;
		Settings.SceneFringeIntensity = 0.35f;
		Settings.bOverride_FilmGrainIntensity = true;
		Settings.FilmGrainIntensity = 0.20f;
		Settings.bOverride_ColorSaturation = true;
		Settings.ColorSaturation = FVector4(0.95, 0.95, 0.95, 1.0);
		Settings.bOverride_ColorContrast = true;
		Settings.ColorContrast = FVector4(1.03, 1.03, 1.03, 1.0);
	}

	// Warm sodium/red lamps. The lamp near the start also lights the survivor.
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, RedGlow,
		FVector(-1850.f, 250.f, 0.f), 440.f, FLinearColor(1.0f, 0.36f, 0.17f), 320.f, 1700.f);
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, RedGlow,
		FVector(350.f, 900.f, 0.f), 470.f, FLinearColor(1.0f, 0.20f, 0.10f), 500.f, 2300.f);
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, ColdGlow,
		FVector(1150.f, -1300.f, 0.f), 470.f, FLinearColor(0.55f, 0.78f, 0.66f), 380.f, 2100.f);
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, RedGlow,
		FVector(2850.f, 1650.f, 0.f), 500.f, FLinearColor(1.0f, 0.20f, 0.11f), 600.f, 2600.f);
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, RedGlow,
		FVector(250.f, -2500.f, 0.f), 480.f, FLinearColor(1.0f, 0.22f, 0.12f), 480.f, 2300.f);
	SpawnLamp(World, CubeMesh, CylinderMesh, DarkMetal, RedGlow,
		FVector(3050.f, -1450.f, 0.f), 480.f, FLinearColor(1.0f, 0.24f, 0.13f), 450.f, 2300.f);

	UE_LOG(LogNWS, Log, TEXT("NWS: Prototype arena built."));
}
