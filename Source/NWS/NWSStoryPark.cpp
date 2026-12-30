// Chapter II — «никого нет.»
// An empty, foggy Victory Park in Mozdok: entrance arch, alley of busts, the
// memorial airplane, Ferris wheel, carousel, swing ride, roller coaster, pond
// and beach with the Island of Hospitality, and a huge silent forest edge.
// Everything is built procedurally from the project's existing story materials
// and the free Fab "Mobile Trees Model" trees; no online assets are loaded.

#include "NWSStoryPlayerController.h"

#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Scene.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NWS.h"
#include "NWSStoryPawn.h"
#include "SNWSStoryHud.h"

namespace
{
	const FVector ParkStartLocation(-36900.f, 0.f, 96.f);
	const float ParkWalkSpeed = 310.f;
	const float ParkRunSpeed = 560.f;
	const float ParkMouseSens = 0.24f;
	const float ParkFadeSeconds = 3.0f;
	const float ParkHintStart = 2.8f;
	const float ParkHintEnd = 8.4f;
	const float FabTreeNativeHeight = 2419.64f;

	struct FParkKit
	{
		UWorld* World = nullptr;
		UStaticMesh* Cube = nullptr;
		UStaticMesh* Cylinder = nullptr;
		UStaticMesh* Sphere = nullptr;
		UStaticMesh* Cone = nullptr;

		AStaticMeshActor* Make(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Center,
			const FVector& Scale, const FRotator& Rot, bool bCollide, bool bShadow)
		{
			if (!World || !Mesh) { return nullptr; }
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			P.ObjectFlags |= RF_Transient;
			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
				FTransform(Rot, Center), P);
			if (!Actor) { return nullptr; }
			UStaticMeshComponent* Component = Actor->GetStaticMeshComponent();
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(Mesh);
			if (Material) { Component->SetMaterial(0, Material); }
			Component->SetCastShadow(bShadow);
			if (bCollide)
			{
				Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Component->SetCollisionProfileName(TEXT("BlockAll"));
			}
			else
			{
				Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			Actor->SetActorScale3D(Scale);
			return Actor;
		}

		AStaticMeshActor* Box(float X, float Y, float Z, float SX, float SY, float SZ, UMaterialInterface* Material,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cube, Material, FVector(X, Y, Z), FVector(SX, SY, SZ) / 100.f, Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Cyl(float X, float Y, float Z, float Radius, float Height, UMaterialInterface* Material,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cylinder, Material, FVector(X, Y, Z),
				FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f), Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Ellipse(float X, float Y, float Z, float RadiusX, float RadiusY, float Height,
			UMaterialInterface* Material, bool bCollide = false, bool bShadow = false)
		{
			return Make(Cylinder, Material, FVector(X, Y, Z),
				FVector(RadiusX * 2.f / 100.f, RadiusY * 2.f / 100.f, Height / 100.f), FRotator::ZeroRotator, bCollide, bShadow);
		}

		AStaticMeshActor* Ball(float X, float Y, float Z, float RX, float RY, float RZ, UMaterialInterface* Material,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Sphere, Material, FVector(X, Y, Z),
				FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f), Rot, bCollide, bShadow);
		}

		AStaticMeshActor* ConeAt(float X, float Y, float Z, float Radius, float Height, UMaterialInterface* Material,
			bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cone, Material, FVector(X, Y, Z), FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f),
				Rot, false, bShadow);
		}

		AStaticMeshActor* Beam(const FVector& A, const FVector& B, float Thickness, UMaterialInterface* Material,
			bool bCollide = false, bool bShadow = true)
		{
			const FVector Delta = B - A;
			const float Length = FMath::Max(1.f, Delta.Size());
			const FVector Direction = Delta / Length;
			const FRotator Rot = FRotationMatrix::MakeFromX(Direction).Rotator();
			return Make(Cube, Material, (A + B) * 0.5f, FVector(Length / 100.f, Thickness / 100.f, Thickness / 100.f),
				Rot, bCollide, bShadow);
		}

		AStaticMeshActor* PathSegment(const FVector2D& A, const FVector2D& B, float Width, UMaterialInterface* Material)
		{
			const FVector2D Delta = B - A;
			const float Length = FMath::Max(1.f, Delta.Size());
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
			return Make(Cube, Material, FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, 2.2f),
				FVector(Length / 100.f, Width / 100.f, 0.045f), FRotator(0.f, Yaw, 0.f), false, false);
		}
	};

	UMaterialInterface* ParkMat(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/NWS/Story/%s.%s"), Name, Name);
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Material)
		{
			UE_LOG(LogNWS, Warning, TEXT("NWS PARK: missing material %s"), *Path);
		}
		return Material;
	}

	UStaticMesh* ParkMesh(const TCHAR* Path)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Mesh)
		{
			UE_LOG(LogNWS, Warning, TEXT("NWS PARK: missing mesh %s"), Path);
		}
		return Mesh;
	}

	bool ParkTreeClear(float X, float Y)
	{
		if (X < -40500.f || X > 39500.f || Y < -31500.f || Y > 31500.f) { return false; }
		// Main alley, side alleys and the plaza stay open.
		if (X > -40500.f && X < 15000.f && FMath::Abs(Y) < 900.f) { return false; }
		if (FMath::Abs(X + 18000.f) < 800.f && FMath::Abs(Y) < 27000.f) { return false; }
		if (FMath::Abs(X - 6000.f) < 700.f && Y > -25000.f && Y < 16500.f) { return false; }
		if (FMath::Abs(X - 14500.f) < 720.f && Y > -26000.f && Y < 11000.f) { return false; }
		if (FVector2D(X, Y).SizeSquared() < 8500.f * 8500.f) { return false; }

		// Pond, beach, pier, island and water attractions.
		const float PX = (X - 8000.f) / 16000.f;
		const float PY = (Y - 20000.f) / 10400.f;
		if (PX * PX + PY * PY < 1.2f) { return false; }
		if (X > -6000.f && X < 20000.f && Y > 7800.f && Y < 12800.f) { return false; }
		if (FVector2D(X + 2600.f, Y - 15000.f).SizeSquared() < 4300.f * 4300.f) { return false; }

		// Fairground rides and their clearings.
		if (FVector2D(X + 6000.f, Y + 15000.f).SizeSquared() < 6800.f * 6800.f) { return false; }
		if (FVector2D(X - 12500.f, Y + 6500.f).SizeSquared() < 3400.f * 3400.f) { return false; }
		if (FVector2D(X - 14000.f, Y - 7000.f).SizeSquared() < 2200.f * 2200.f) { return false; }
		if (X > 18500.f && X < 27000.f && Y > -27000.f && Y < -7800.f) { return false; }
		return true;
	}
}

void ANWSStoryPlayerController::BuildParkWorld()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;

	UStaticMesh* Cube = ParkMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = ParkMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = ParkMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = ParkMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	UMaterialInterface* MGrass = ParkMat(TEXT("M_StoryPlasterSage"));
	UMaterialInterface* MGround = ParkMat(TEXT("M_StoryForestGround"));
	UMaterialInterface* MSidewalk = ParkMat(TEXT("M_StorySidewalk"));
	UMaterialInterface* MAsphalt = ParkMat(TEXT("M_StoryAsphaltV2"));
	UMaterialInterface* MPlaster = ParkMat(TEXT("M_StoryPlaster"));
	UMaterialInterface* MWhite = ParkMat(TEXT("M_StoryWhite"));
	UMaterialInterface* MSteel = ParkMat(TEXT("M_StorySteel"));
	UMaterialInterface* MDarkMetal = ParkMat(TEXT("M_StoryDarkMetal"));
	UMaterialInterface* MGold = ParkMat(TEXT("M_StoryGold"));
	UMaterialInterface* MOak = ParkMat(TEXT("M_StoryOak"));
	UMaterialInterface* MWater = ParkMat(TEXT("M_StoryWater"));
	UMaterialInterface* MBulb = ParkMat(TEXT("M_StoryWarmBulb"));
	UMaterialInterface* MRoof = ParkMat(TEXT("M_StoryRoof"));
	UMaterialInterface* MRed = ParkMat(TEXT("M_StoryBookRed"));
	UMaterialInterface* MBlue = ParkMat(TEXT("M_StoryBookBlue"));
	UMaterialInterface* MGreen = ParkMat(TEXT("M_StoryForestShrub"));
	UMaterialInterface* MSage = ParkMat(TEXT("M_StoryPlasterSage"));
	UMaterialInterface* MRock = ParkMat(TEXT("M_StoryForestRock"));
	UMaterialInterface* MHedge = ParkMat(TEXT("M_StoryPlant"));
	FParkKit Kit{World, Cube, Cylinder, Sphere, Cone};
	if (!Cube || !Cylinder || !Sphere || !Cone) { return; }

	// Dusk sky, a pale clouded sun and a light blue-grey fog that swallows the far end of the park.
	World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, P);
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
		FTransform(FRotator(-26.f, -34.f, 0.f), FVector(0.f, 0.f, 3000.f)), P))
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensity(0.30f);
			L->SetLightColor(FLinearColor(0.52f, 0.62f, 0.86f), false);
			L->SetAtmosphereSunLight(true);
			L->SetCastShadows(true);
			L->SetForwardShadingPriority(5);
		}
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, P))
	{
		if (USkyLightComponent* S = Sky->GetLightComponent())
		{
			S->SetMobility(EComponentMobility::Movable);
			S->SetRealTimeCapture(true);
			S->SetIntensity(0.25f);
			S->SetLowerHemisphereColor(FLinearColor(0.028f, 0.038f, 0.065f, 1.f));
			S->RecaptureSky();
		}
	}
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(),
		FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -50.f)), P))
	{
		if (UExponentialHeightFogComponent* F = Fog->GetComponent())
		{
			F->SetMobility(EComponentMobility::Movable);
			F->SetFogDensity(0.030f);
			F->SetFogHeightFalloff(0.055f);
			F->SetFogMaxOpacity(0.72f);
			F->SetStartDistance(160.f);
			F->SetFogInscatteringColor(FLinearColor(0.115f, 0.145f, 0.205f, 1.f));
		}
	}
	if (APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, P))
	{
		PP->bUnbound = true;
		PP->Priority = 2.f;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = -1.75f;
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = -1.75f;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.0f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.56f;
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.44f;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.22f;
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.46f, 0.50f, 0.58f, 1.f);
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1.08f, 1.08f, 1.09f, 1.f);
	}

	// The park floor and its dark misty horizon.
	Kit.Box(0.f, 0.f, -20.f, 88000.f, 70000.f, 40.f, MGrass, true, false);
	// Low hedges keep the visitor inside the huge park.
	Kit.Box(-39700.f, 0.f, 130.f, 260.f, 64000.f, 260.f, MHedge, true, false);
	Kit.Box(38700.f, 0.f, 130.f, 260.f, 64000.f, 260.f, MHedge, true, false);
	Kit.Box(0.f, -32000.f, 130.f, 79000.f, 260.f, 260.f, MHedge, true, false);
	Kit.Box(0.f, 32000.f, 130.f, 79000.f, 260.f, 260.f, MHedge, true, false);

	// ---- Alleys and the central plaza ------------------------------------------------
	Kit.Box(-14400.f, 0.f, 2.3f, 51200.f, 720.f, 4.6f, MSidewalk, false, false); // entrance -> plaza -> pond path
	Kit.Box(-18000.f, 0.f, 2.4f, 500.f, 56000.f, 4.8f, MSidewalk, false, false); // first cross alley
	Kit.Box(6000.f, -4000.f, 2.4f, 440.f, 42000.f, 4.8f, MSidewalk, false, false); // second cross alley
	Kit.Box(14500.f, -7600.f, 2.4f, 420.f, 36000.f, 4.8f, MSidewalk, false, false); // fairground promenade
	Kit.Box(8500.f, 9400.f, 2.5f, 23000.f, 460.f, 5.f, MSidewalk, false, false); // beach alley
	Kit.Cyl(0.f, 0.f, 2.6f, 7400.f, 5.2f, MSidewalk, false, false); // round central plaza
	Kit.Cyl(0.f, 0.f, 3.0f, 4500.f, 5.4f, MAsphalt, false, false); // inner dark circle
	Kit.Cyl(0.f, 0.f, 5.7f, 700.f, 16.f, MPlaster, false, true); // low mosaic pedestal
	// Partly overgrown grass strips between asphalt and the main paths.
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = -31000.f + i * 5300.f;
		Kit.Box(X, -620.f, 4.6f, 2100.f, 200.f, 3.2f, MGreen, false, false);
		Kit.Box(X, 620.f, 4.6f, 2100.f, 200.f, 3.2f, MGreen, false, false);
	}

	// ---- Entrance arch "ПАРК ПОБЕДЫ" ------------------------------------------------
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		Kit.Box(-34200.f, 1350.f * Side, 440.f, 230.f, 230.f, 880.f, MDarkMetal, true, true);
		Kit.Box(-34200.f, 1350.f * Side, 45.f, 310.f, 310.f, 90.f, MPlaster, true, true);
		Kit.Box(-34200.f, 1350.f * Side, 905.f, 290.f, 290.f, 70.f, MGold, false, true);
	}
	Kit.Box(-34200.f, 0.f, 1000.f, 240.f, 2920.f, 190.f, MDarkMetal, false, true);
	Kit.Box(-33940.f, 0.f, 1110.f, 120.f, 2600.f, 130.f, MGold, false, true);
	Kit.Box(-33940.f, 0.f, 935.f, 90.f, 2480.f, 60.f, MWhite, false, true);
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		Kit.Cyl(-34200.f, 1500.f * Side, 170.f, 120.f, 340.f, MPlaster, true, true);
		Kit.Ball(-34200.f, 1500.f * Side, 380.f, 95.f, 95.f, 95.f, MGold, false, true);
	}
	Kit.Box(-34100.f, -1450.f, 780.f, 14.f, 80.f, 760.f, MRed, false, true);
	Kit.Box(-34100.f, 1450.f, 780.f, 14.f, 80.f, 760.f, MBlue, false, true);
	if (ATextRenderActor* Sign = World->SpawnActor<ATextRenderActor>(ATextRenderActor::StaticClass(),
		FTransform(FRotator(0.f, 180.f, 0.f), FVector(-34335.f, 0.f, 1000.f)), P))
	{
		if (UTextRenderComponent* T = Sign->GetTextRender())
		{
			// TextRender's built-in font has no Cyrillic glyphs; use the Latin park sign.
			T->SetText(FText::FromString(TEXT("VICTORY PARK")));
			T->SetTextRenderColor(FColor(232, 224, 206));
			T->SetWorldSize(96.f);
			T->SetHorizontalAlignment(EHTA_Center);
			T->SetVerticalAlignment(EVRTA_TextCenter);
		}
	}

	// ---- Alley of busts (the real park has many memorial busts along its alleys) ----
	for (int32 i = 0; i < 12; ++i)
	{
		const float X = -31800.f + i * 1620.f;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const float Y = 1080.f * Side;
			Kit.Box(X, Y, 115.f, 96.f, 96.f, 230.f, MPlaster, true, true);
			Kit.Box(X, Y, 240.f, 130.f, 130.f, 24.f, MSage, false, true);
			Kit.Cyl(X, Y, 300.f, 30.f, 90.f, MDarkMetal, false, true);
			Kit.Ball(X, Y, 395.f, 36.f, 38.f, 50.f, MDarkMetal, false, true);
			Kit.Box(X, Y, 340.f, 96.f, 40.f, 64.f, MDarkMetal, false, true);
		}
	}

	// ---- Lamp posts and benches along the main alley --------------------------------
	auto AddLamp = [&](float X, float Y, bool bAddLight)
	{
		Kit.Cyl(X, Y, 16.f, 34.f, 32.f, MDarkMetal, true, true);
		Kit.Cyl(X, Y, 220.f, 9.f, 400.f, MDarkMetal, true, true);
		Kit.Box(X, Y, 430.f, 46.f, 46.f, 56.f, MBulb, false, true);
		Kit.ConeAt(X, Y, 478.f, 38.f, 44.f, MDarkMetal);
		Kit.Box(X, Y, 414.f, 66.f, 66.f, 8.f, MDarkMetal, false, true);
		if (bAddLight)
		{
			if (APointLight* Light = World->SpawnActor<APointLight>(APointLight::StaticClass(),
				FTransform(FVector(X, Y, 440.f)), P))
			{
				if (UPointLightComponent* C = Cast<UPointLightComponent>(Light->GetLightComponent()))
				{
					C->SetMobility(EComponentMobility::Movable);
					C->SetIntensityUnits(ELightUnits::Candelas);
					C->SetIntensity(85.f);
					C->SetLightColor(FLinearColor(1.f, 0.68f, 0.36f), false);
					C->SetAttenuationRadius(1300.f);
					C->SetSourceRadius(22.f);
					C->SetCastShadows(false);
				}
			}
		}
	};
	auto AddBench = [&](float X, float Y, float Yaw)
	{
		const FRotator R(0.f, Yaw, 0.f);
		Kit.Box(X, Y, 44.f, 250.f, 58.f, 13.f, MOak, false, true, R);
		Kit.Box(X, Y + 22.f, 82.f, 250.f, 11.f, 66.f, MOak, false, true, R);
		Kit.Box(X - 96.f, Y, 22.f, 10.f, 54.f, 48.f, MDarkMetal, false, true, R);
		Kit.Box(X + 96.f, Y, 22.f, 10.f, 54.f, 48.f, MDarkMetal, false, true, R);
	};
	for (int32 i = 0; i < 13; ++i)
	{
		const float X = -32400.f + i * 3300.f;
		AddLamp(X, -820.f, i % 2 == 0);
		AddLamp(X, 820.f, i % 2 == 1);
		if (i >= 1 && i < 12)
		{
			AddBench(X + 1500.f, 760.f, 0.f);
			AddBench(X + 1500.f, -760.f, 180.f);
		}
	}
	for (int32 i = 0; i < 6; ++i)
	{
		AddLamp(-18000.f, -19000.f + i * 7200.f, i % 2 == 0);
		AddLamp(6000.f, -21000.f + i * 6900.f, i % 2 == 1);
	}
	// Warm pools of light around the empty rides, beach and forest paths.
	for (int32 i = 0; i < 5; ++i)
	{
		AddLamp(-1000.f + i * 4000.f, 10450.f, true);
	}
	AddLamp(-10200.f, -10500.f, true);
	AddLamp(-1800.f, -10500.f, true);
	AddLamp(-10200.f, -19500.f, true);
	AddLamp(-1800.f, -19500.f, true);
	AddLamp(9700.f, -9500.f, true);
	AddLamp(15400.f, -9500.f, true);
	AddLamp(12750.f, 7000.f, true);
	AddLamp(15150.f, 7000.f, true);
	AddLamp(20500.f, -12000.f, true);
	AddLamp(25800.f, -12000.f, true);
	AddLamp(20500.f, -20500.f, true);
	AddLamp(25800.f, -20500.f, true);

	// ---- Ferris wheel -----------------------------------------------------------------
	{
		const float CX = -6000.f, CY = -15000.f, HubZ = 7300.f, R = 4750.f;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const float Y = CY + Side * 210.f;
			Kit.Beam(FVector(CX - 2700.f, Y, 30.f), FVector(CX, Y, HubZ), 115.f, MSteel, true, true);
			Kit.Beam(FVector(CX + 2700.f, Y, 30.f), FVector(CX, Y, HubZ), 115.f, MSteel, true, true);
			Kit.Beam(FVector(CX - 1700.f, Y, 2100.f), FVector(CX + 1200.f, Y, 4200.f), 42.f, MDarkMetal, false, true);
		}
		Kit.Cyl(CX, CY, HubZ, 74.f, 920.f, MDarkMetal, false, true, FRotator(90.f, 0.f, 0.f));
		Kit.Cyl(CX, CY, HubZ, 220.f, 60.f, MGold, false, true, FRotator(90.f, 0.f, 0.f));
		Kit.Box(CX - 3260.f, CY, 550.f, 320.f, 540.f, 1100.f, MRoof, true, true);
		Kit.Box(CX + 3260.f, CY, 550.f, 320.f, 540.f, 1100.f, MRoof, true, true);
		for (int32 i = 0; i < 24; ++i)
		{
			const float A = 2.f * PI * static_cast<float>(i) / 24.f;
			const float B = 2.f * PI * static_cast<float>(i + 1) / 24.f;
			const FVector Hub(CX, CY, HubZ);
			const FVector PA = Hub + FVector(FMath::Cos(A) * R, 0.f, FMath::Sin(A) * R);
			const FVector PB = Hub + FVector(FMath::Cos(B) * R, 0.f, FMath::Sin(B) * R);
			Kit.Beam(PA, PB, 34.f, MSteel, false, true);
			if (i % 2 == 0)
			{
				Kit.Beam(Hub, PA, 22.f, MDarkMetal, false, true);
				UMaterialInterface* CabinMat = (i % 4 == 0) ? MRed : (i % 4 == 2) ? MGold : MBlue;
				Kit.Box(PA.X, CY, PA.Z - 40.f, 210.f, 200.f, 170.f, CabinMat, false, true);
				Kit.Box(PA.X, CY, PA.Z + 52.f, 236.f, 226.f, 18.f, MDarkMetal, false, true);
				Kit.Box(PA.X, CY - 101.f, PA.Z - 44.f, 92.f, 6.f, 64.f, MWhite, false, false);
			}
		}
		Kit.Cyl(CX, CY, 30.f, 3300.f, 60.f, MSidewalk, false, false);
	}

	// ---- Carousel ---------------------------------------------------------------------
	{
		const float CX = 12500.f, CY = -6500.f;
		Kit.Cyl(CX, CY, 25.f, 2650.f, 50.f, MDarkMetal, false, false);
		Kit.Cyl(CX, CY, 80.f, 2280.f, 110.f, MWhite, true, true);
		Kit.Cyl(CX, CY, 680.f, 95.f, 1220.f, MDarkMetal, false, true);
		Kit.Cyl(CX, CY, 270.f, 2350.f, 70.f, MGold, false, true);
		Kit.ConeAt(CX, CY, 1600.f, 2500.f, 660.f, MRed);
		Kit.ConeAt(CX, CY, 1980.f, 290.f, 240.f, MGold);
		Kit.Cyl(CX, CY, 1540.f, 2480.f, 55.f, MGold, false, true);
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = 2.f * PI * static_cast<float>(i) / 8.f;
			const float X = CX + FMath::Cos(A) * 1550.f;
			const float Y = CY + FMath::Sin(A) * 1550.f;
			Kit.Cyl(X, Y, 650.f, 15.f, 980.f, MGold, false, true);
			UMaterialInterface* HorseMat = (i % 3 == 0) ? MRed : (i % 3 == 1) ? MWhite : MBlue;
			Kit.Box(X, Y, 540.f, 180.f, 62.f, 72.f, HorseMat, false, true, FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f));
			Kit.Box(X, Y, 590.f, 70.f, 44.f, 100.f, MDarkMetal, false, true);
			Kit.Box(X + 92.f * FMath::Cos(A + 1.57f), Y + 92.f * FMath::Sin(A + 1.57f), 590.f, 34.f, 34.f, 56.f, HorseMat, false, true);
		}
	}

	// ---- Swing ride / chairoplane -----------------------------------------------------
	{
		const float CX = 14000.f, CY = 7000.f;
		Kit.Cyl(CX, CY, 24.f, 950.f, 48.f, MDarkMetal, true, true);
		Kit.Cyl(CX, CY, 850.f, 52.f, 1700.f, MSteel, false, true);
		Kit.ConeAt(CX, CY, 1770.f, 1550.f, 470.f, MBlue);
		Kit.Cyl(CX, CY, 1540.f, 1510.f, 60.f, MGold, false, true);
		Kit.ConeAt(CX, CY, 2010.f, 140.f, 170.f, MGold);
		for (int32 i = 0; i < 10; ++i)
		{
			const float A = 2.f * PI * static_cast<float>(i) / 10.f;
			const float X = CX + FMath::Cos(A) * 1280.f;
			const float Y = CY + FMath::Sin(A) * 1280.f;
			Kit.Cyl(X, Y, 1130.f, 7.f, 900.f, MSteel, false, false);
			UMaterialInterface* SeatMat = (i % 2 == 0) ? MRed : MGold;
			Kit.Box(X, Y, 700.f, 86.f, 54.f, 16.f, SeatMat, false, true);
			Kit.Box(X, Y + 25.f, 738.f, 86.f, 10.f, 62.f, SeatMat, false, true);
		}
	}

	// ---- Roller coaster: a long skeletal silhouette rising above the fog ---------------
	{
		const float CX = 22800.f;
		const int32 N = 12;
		FVector PrevL, PrevR;
		for (int32 i = 0; i <= N; ++i)
		{
			const float T = static_cast<float>(i) / static_cast<float>(N);
			const float Y = FMath::Lerp(-26200.f, -8400.f, T);
			const float Z = 1100.f + 5400.f * FMath::Pow(FMath::Sin(PI * T), 1.6f)
				+ 900.f * FMath::Pow(FMath::Sin(2.f * PI * T), 2.f);
			const FVector L(CX - 175.f, Y, Z), R(CX + 175.f, Y, Z);
			if (i > 0)
			{
				Kit.Beam(PrevL, L, 46.f, MSteel, false, true);
				Kit.Beam(PrevR, R, 46.f, MSteel, false, true);
			}
			Kit.Beam(L, R, 32.f, MDarkMetal, false, true);
			if (i % 2 == 0)
			{
				Kit.Beam(FVector(CX - 430.f, Y, 0.f), FVector(CX - 175.f, Y, Z), 55.f, MDarkMetal, false, true);
				Kit.Beam(FVector(CX + 430.f, Y, 0.f), FVector(CX + 175.f, Y, Z), 55.f, MDarkMetal, false, true);
				Kit.Beam(FVector(CX - 430.f, Y, 900.f), FVector(CX + 430.f, Y, Z * 0.55f), 36.f, MDarkMetal, false, true);
			}
			PrevL = L; PrevR = R;
		}
		Kit.Box(CX, -27500.f, 430.f, 1450.f, 1900.f, 860.f, MRoof, true, true); // station
		Kit.Box(CX, -28650.f, 690.f, 1500.f, 260.f, 100.f, MGold, false, true);
	}

	// ---- Pond, beach, pier, Island of Hospitality and catamarans ----------------------
	{
		const float PX = 8000.f, PY = 20000.f;
		Kit.Ellipse(PX, PY, 1.f, 16800.f, 10900.f, 3.f, MGround, false, false);
		Kit.Ellipse(PX, PY, 4.f, 15100.f, 9100.f, 7.f, MWater, false, true);
		// Sand beach along the near shore.
		Kit.Box(8200.f, 9400.f, 5.f, 24500.f, 2000.f, 10.f, MPlaster, false, false);
		Kit.Ellipse(8200.f, 10500.f, 5.f, 12300.f, 1450.f, 8.f, MPlaster, false, false);
		for (int32 i = 0; i < 8; ++i)
		{
			const float X = 1200.f + i * 1900.f;
			const float Y = 9700.f + (i % 2) * 250.f;
			Kit.Box(X, Y, 42.f, 190.f, 58.f, 16.f, MWhite, false, true);
			Kit.Box(X, Y + 25.f, 82.f, 190.f, 12.f, 64.f, MWhite, false, true, FRotator(-18.f, 0.f, 0.f));
			Kit.Cyl(X + 130.f, Y - 90.f, 170.f, 7.f, 340.f, MDarkMetal, false, true);
			const float A = 2.f * PI * static_cast<float>(i) / 8.f;
			Kit.ConeAt(X + 130.f, Y - 90.f, 335.f, 170.f, 75.f, (i % 3 == 0) ? MRed : (i % 3 == 1) ? MBlue : MGold);
		}
		// Pier.
		Kit.Box(8300.f, 12800.f, 62.f, 410.f, 4300.f, 16.f, MOak, false, true);
		for (int32 i = 0; i < 5; ++i)
		{
			Kit.Cyl(8110.f, 11100.f + i * 850.f, 66.f, 17.f, 500.f, MDarkMetal, false, true);
			Kit.Cyl(8490.f, 11100.f + i * 850.f, 66.f, 17.f, 500.f, MDarkMetal, false, true);
		}
		Kit.Box(8300.f, 14800.f, 62.f, 1280.f, 680.f, 16.f, MOak, false, true);
		if (APointLight* Glow = World->SpawnActor<APointLight>(APointLight::StaticClass(),
			FTransform(FVector(8000.f, 17600.f, 620.f)), P))
		{
			if (UPointLightComponent* C = Cast<UPointLightComponent>(Glow->GetLightComponent()))
			{
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensityUnits(ELightUnits::Candelas);
				C->SetIntensity(1100.f);
				C->SetLightColor(FLinearColor(0.34f, 0.50f, 0.74f), false);
				C->SetAttenuationRadius(7000.f);
				C->SetSourceRadius(120.f);
				C->SetCastShadows(false);
			}
		}
		// A small strip of white modern pavilion by the beach (the resort side of the real park).
		Kit.Box(-700.f, 11600.f, 270.f, 900.f, 520.f, 540.f, MWhite, true, true);
		Kit.ConeAt(-700.f, 11600.f, 640.f, 740.f, 190.f, MRoof);
		Kit.Cyl(-700.f, 11600.f, 200.f, 44.f, 400.f, MDarkMetal, false, true);
		// Island of Hospitality — round wooden deck, little bridge and a low pavilion.
		const float IX = -2600.f, IY = 15000.f;
		Kit.Cyl(IX, IY, 32.f, 3300.f, 64.f, MOak, false, true);
		Kit.Cyl(IX, IY, 68.f, 3180.f, 8.f, MSidewalk, false, false);
		Kit.Box(IX, 11400.f, 68.f, 330.f, 7200.f, 14.f, MOak, false, true);
		for (int32 i = 0; i < 5; ++i)
		{
			Kit.Cyl(IX - 145.f, 8700.f + i * 1400.f, 72.f, 16.f, 260.f, MDarkMetal, false, true);
			Kit.Cyl(IX + 145.f, 8700.f + i * 1400.f, 72.f, 16.f, 260.f, MDarkMetal, false, true);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = 2.f * PI * static_cast<float>(i) / 4.f + PI * 0.25f;
			const float X = IX + FMath::Cos(A) * 750.f;
			const float Y = IY + FMath::Sin(A) * 750.f;
			Kit.Cyl(X, Y, 285.f, 25.f, 430.f, MWhite, false, true);
		}
		Kit.ConeAt(IX, IY, 690.f, 1200.f, 430.f, MRoof);
		Kit.Cyl(IX, IY, 940.f, 60.f, 150.f, MGold, false, true);
		Kit.Box(IX, 16000.f, 130.f, 530.f, 220.f, 110.f, MOak, false, true);
		AddBench(IX - 300.f, 16550.f, 0.f);
		AddBench(IX + 300.f, 16550.f, 0.f);
		// Three empty catamarans moored beyond the pier.
		for (int32 i = 0; i < 3; ++i)
		{
			const float BX = 6500.f + i * 2300.f;
			const float BY = 22000.f + (i % 2) * 2400.f;
			Kit.Box(BX - 95.f, BY, 26.f, 90.f, 480.f, 46.f, MWhite, false, true);
			Kit.Box(BX + 95.f, BY, 26.f, 90.f, 480.f, 46.f, MWhite, false, true);
			Kit.Box(BX, BY, 56.f, 260.f, 380.f, 18.f, MGold, false, true);
			Kit.Cyl(BX, BY, 146.f, 10.f, 180.f, MDarkMetal, false, true);
			Kit.Box(BX, BY, 242.f, 310.f, 390.f, 14.f, MBlue, false, true);
			Kit.Box(BX, BY - 190.f, 140.f, 230.f, 12.f, 145.f, MGold, false, true);
		}
	}

	// ---- Memorial airplane on a tall plinth, the symbol of Mozdok Victory Park ---------
	{
		const float AX = 12000.f, AY = -3000.f;
		Kit.Box(AX, AY, 250.f, 600.f, 600.f, 500.f, MPlaster, true, true);
		Kit.Box(AX, AY, 505.f, 720.f, 720.f, 30.f, MDarkMetal, false, true);
		// Fuselage along X.
		Kit.Cyl(AX, AY, 910.f, 95.f, 1180.f, MSteel, false, true, FRotator(90.f, 0.f, 0.f));
		Kit.Ball(AX + 560.f, AY, 910.f, 110.f, 74.f, 76.f, MSteel, false, true);
		Kit.ConeAt(AX - 780.f, AY, 910.f, 120.f, 420.f, MSteel, false, FRotator(0.f, 0.f, 90.f));
		// Swept wings and tail.
		Kit.Box(AX - 80.f, AY, 910.f, 370.f, 1800.f, 34.f, MSteel, false, true, FRotator(0.f, 0.f, 0.f));
		Kit.Box(AX - 470.f, AY, 920.f, 130.f, 660.f, 26.f, MSteel, false, true);
		Kit.Box(AX - 520.f, AY, 1110.f, 150.f, 44.f, 430.f, MSteel, false, true);
		// Red star marking on the wings.
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Kit.Box(AX - 100.f, AY + 520.f * Side, 930.f, 110.f, 110.f, 5.f, MRed, false, false, FRotator(0.f, 45.f, 0.f));
		}
		// Tilted steel columns under the aircraft, like a real raised memorial.
		Kit.Beam(FVector(AX - 230.f, AY - 330.f, 520.f), FVector(AX - 140.f, AY - 260.f, 870.f), 42.f, MDarkMetal, false, true);
		Kit.Beam(FVector(AX - 230.f, AY + 330.f, 520.f), FVector(AX - 140.f, AY + 260.f, 870.f), 42.f, MDarkMetal, false, true);
	}

	// ---- Scattered concrete blocks, low bushes and litter-less empty benches ----------
	FRandomStream Rng(20261231);
	for (int32 i = 0; i < 80; ++i)
	{
		const float X = Rng.FRandRange(-38000.f, 37500.f);
		const float Y = Rng.FRandRange(-30000.f, 30000.f);
		if (!ParkTreeClear(X, Y)) { continue; }
		const float S = Rng.FRandRange(55.f, 110.f);
		Kit.Ball(X, Y, S * 0.45f, S, S * Rng.FRandRange(0.8f, 1.2f), S * 0.68f,
			(i % 3 == 0) ? MGreen : MGreen, false, true, FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f));
	}
	for (int32 i = 0; i < 24; ++i)
	{
		const float X = Rng.FRandRange(-21000.f, 17000.f);
		const float Y = Rng.FRandRange(-24000.f, 9000.f);
		if (!ParkTreeClear(X, Y)) { continue; }
		Kit.Box(X, Y, 30.f, 80.f, 80.f, 60.f, MRock, false, true, FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f));
	}
	// A few abandoned-looking signs/ticket booths in the fairground.
	for (int32 i = 0; i < 3; ++i)
	{
		const float X = 16300.f + i * 2300.f;
		const float Y = -9800.f;
		Kit.Box(X, Y, 130.f, 280.f, 180.f, 260.f, MSage, true, true);
		Kit.ConeAt(X, Y, 320.f, 230.f, 140.f, MRoof);
		Kit.Box(X, Y - 92.f, 180.f, 100.f, 8.f, 70.f, MWhite, false, true);
	}

	// ---- The huge empty forest edge: 480 Fab trees, instanced --------------------------
	ParkInstancesActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (ParkInstancesActor)
	{
		USceneComponent* Root = NewObject<USceneComponent>(ParkInstancesActor, TEXT("ParkInstanceRoot"));
		Root->SetMobility(EComponentMobility::Movable);
		ParkInstancesActor->SetRootComponent(Root);
		Root->RegisterComponent();
		ParkInstancesActor->AddInstanceComponent(Root);
		auto MakeISM = [&](UStaticMesh* Mesh, UMaterialInterface* Material, bool bCollide, bool bShadow) -> UInstancedStaticMeshComponent*
		{
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(ParkInstancesActor, NAME_None, RF_Transient);
			C->SetMobility(EComponentMobility::Movable);
			C->SetupAttachment(Root);
			C->SetStaticMesh(Mesh);
			if (Material) { C->SetMaterial(0, Material); }
			C->SetCastShadow(bShadow);
			if (bCollide)
			{
				C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				C->SetCollisionProfileName(TEXT("BlockAll"));
			}
			else { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			ParkInstancesActor->AddInstanceComponent(C);
			C->RegisterComponent();
			return C;
		};
		ParkTrunks = MakeISM(Cylinder, ParkMat(TEXT("M_StoryForestBark")), true, false);
		if (ParkTrunks) { ParkTrunks->SetVisibility(false); }
		UStaticMesh* FabTreeMesh = ParkMesh(TEXT("/Game/NWS/Story/FabTrees/SM_FabMobileTree.SM_FabMobileTree"));
		ParkTrees = MakeISM(FabTreeMesh, nullptr, false, true);
		if (ParkTrees && ParkTrunks)
		{
			FRandomStream TreeRng(90210);
			int32 Placed = 0;
			int32 Attempts = 0;
			while (Placed < 480 && Attempts < 9000)
			{
				++Attempts;
				const float X = TreeRng.FRandRange(-38500.f, 37800.f);
				const float Y = TreeRng.FRandRange(-30500.f, 30500.f);
				if (!ParkTreeClear(X, Y)) { continue; }
				// Leave the middle of the park sparser and the edges dense and dark.
				const float Edge = FMath::Max(FMath::Abs(X) / 39000.f, FMath::Abs(Y) / 31000.f);
				if (Edge < 0.55f && TreeRng.FRand() < 0.72f) { continue; }
				const float DesiredHeight = FMath::Lerp(900.f, 1450.f, TreeRng.FRand());
				const float Scale = DesiredHeight / FabTreeNativeHeight;
				const float Yaw = TreeRng.FRandRange(0.f, 360.f);
				const float Tilt = TreeRng.FRandRange(-1.8f, 1.8f);
				ParkTrees->AddInstance(FTransform(FRotator(Tilt, Yaw, TreeRng.FRandRange(-2.f, 2.f)),
					FVector(X, Y, 0.f), FVector(Scale)));
				const float Radius = FMath::Lerp(19.f, 32.f, TreeRng.FRand());
				ParkTrunks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, Y, 130.f),
					FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, 2.6f)));
				++Placed;
			}
			UE_LOG(LogNWS, Log, TEXT("NWS PARK: planted %d Fab trees and %d trunk colliders."), Placed, ParkTrunks->GetInstanceCount());
		}
	}
}

void ANWSStoryPlayerController::SpawnParkPawn()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	FVector StartLocation = ParkStartLocation;
	float StartYaw = 0.f;
	FParse::Value(FCommandLine::Get(), TEXT("NWSDevParkX="), StartLocation.X);
	FParse::Value(FCommandLine::Get(), TEXT("NWSDevParkY="), StartLocation.Y);
	FParse::Value(FCommandLine::Get(), TEXT("NWSDevParkYaw="), StartYaw);
	StoryPawn = World->SpawnActor<ANWSStoryPawn>(ANWSStoryPawn::StaticClass(), StartLocation, FRotator::ZeroRotator, P);
	if (!StoryPawn)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS PARK: could not spawn the first-person pawn."));
		return;
	}
	StoryPawn->ConfigureForHouse();
	StoryPawn->SetMirrorBodyVisible(false);
	Possess(StoryPawn);
	StoryPawn->SetActorLocation(StartLocation);
	SetControlRotation(FRotator(0.f, StartYaw, 0.f));
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Walking);
		Movement->MaxWalkSpeed = ParkWalkSpeed;
		Movement->MaxAcceleration = 1800.f;
		Movement->BrakingDecelerationWalking = 1500.f;
		Movement->JumpZVelocity = 380.f;
		Movement->bOrientRotationToMovement = false;
	}
}

void ANWSStoryPlayerController::BeginParkScene()
{
	bParkMode = true;
	bHouseMode = false;
	bForestMode = false;
	bHouseEndingShown = false;
	bHouseOutroActive = false;
	bForestEndingShown = false;
	bForestFinaleActive = false;
	bReturningToMenu = false;
	bPauseMenuOpen = false;
	PauseToggleGuard = 0.f;
	ParkTime = 0.f;
	ParkFadeAlpha = 1.f;
	ParkLogAccum = 0.f;

	BuildParkWorld();
	SpawnParkPawn();
	CreateStoryHud();
	ApplyStorySettings();
	if (StoryPawn)
	{
		StoryPawn->SetMirrorBodyVisible(false);
	}
	UpdateParkHudSnapshot();

	if (HouseThemeDistortedSound)
	{
		ParkMusicAudio = UGameplayStatics::SpawnSound2D(this, HouseThemeDistortedSound, 0.46f, 0.78f, 0.f, nullptr, false, false);
		if (ParkMusicAudio) { ParkMusicAudio->bAutoDestroy = false; }
	}
	if (WindSound)
	{
		ParkWindAudio = UGameplayStatics::SpawnSound2D(this, WindSound, 0.23f, 0.67f, 0.f, nullptr, false, false);
		if (ParkWindAudio) { ParkWindAudio->bAutoDestroy = false; }
	}
	UE_LOG(LogNWS, Log, TEXT("NWS PARK: chapter II 'никого нет.' — Mozdok Victory Park is ready; empty, foggy, silent. Player at entrance."));
}

void ANWSStoryPlayerController::UpdateParkHudSnapshot()
{
	FStoryHudSnapshot Next;
	Next.bParkMode = true;
	Next.bForestMode = false;
	Next.bHouseMode = false;
	Next.FadeAlpha = FMath::Clamp(ParkFadeAlpha, 0.f, 1.f);
	Next.CrosshairAlpha = 0.76f;
	Next.bEnding = false;
	Next.ParkSubtitle = FString(TEXT("хм... знакомое место"));
	const float InA = FMath::Clamp((ParkTime - ParkHintStart) / 0.85f, 0.f, 1.f);
	const float OutA = FMath::Clamp((ParkHintEnd - ParkTime) / 1.3f, 0.f, 1.f);
	Next.ParkSubtitleAlpha = InA * OutA;
	HudSnapshot = Next;
}

void ANWSStoryPlayerController::TickPark(float DeltaSeconds)
{
	ParkTime += DeltaSeconds;
	ParkFadeAlpha = 1.f - FMath::Clamp((ParkTime - 0.15f) / ParkFadeSeconds, 0.f, 1.f);
	if (!StoryPawn || !StoryHudWidget.IsValid())
	{
		return;
	}

	// The fade from black takes a few seconds; controls unlock as the park appears.
	if (ParkTime >= 1.0f)
	{
		float MouseX = 0.f, MouseY = 0.f;
		GetInputMouseDelta(MouseX, MouseY);
		FRotator R = GetControlRotation();
		R.Yaw += MouseX * ParkMouseSens * MouseSensitivityScale;
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + MouseY * ParkMouseSens * MouseSensitivityScale, -72.f, 72.f);
		R.Roll = 0.f;
		SetControlRotation(R);

		const FRotator YawRot(0.f, R.Yaw, 0.f);
		const FVector Fwd = YawRot.Vector();
		const FVector Right = FRotator(0.f, R.Yaw + 90.f, 0.f).Vector();
		float Ax = 0.f, Ay = 0.f;
		if (IsInputKeyDown(EKeys::W)) { Ax += 1.f; }
		if (IsInputKeyDown(EKeys::S)) { Ax -= 1.f; }
		if (IsInputKeyDown(EKeys::D)) { Ay += 1.f; }
		if (IsInputKeyDown(EKeys::A)) { Ay -= 1.f; }
		if (Ax != 0.f || Ay != 0.f)
		{
			StoryPawn->AddMovementInput(Fwd, Ax);
			StoryPawn->AddMovementInput(Right, Ay);
		}
		const bool bRunning = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = bRunning ? ParkRunSpeed : ParkWalkSpeed;
		}
		if (WasInputKeyJustPressed(EKeys::SpaceBar)) { StoryPawn->Jump(); }
	}

	UpdateParkHudSnapshot();
	StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
}
