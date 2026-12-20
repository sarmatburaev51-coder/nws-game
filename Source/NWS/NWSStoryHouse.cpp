#include "NWSStoryPlayerController.h"

#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Scene.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NWS.h"
#include "NWSStoryPawn.h"
#include "SNWSStoryHud.h"
#include <initializer_list>

namespace
{
	const float HouseWallH = 270.f;
	const float HouseDoorH = 215.f;
	const float HouseMouseSens = 0.24f;
	const float HouseWalkSpeed = 270.f;
	const float HouseRunSpeed = 470.f;
	const float HouseWakeDuration = 10.45f;
	const float HouseWakeFadeTime = 1.35f;
	const float HousePickupDistance = 290.f;
	const float HousePrepSurfaceZ = 99.9f;
	const FVector HousePrepCenter(338.f, 780.f, 109.f);
	const FVector HousePrepExtent(58.f, 38.f, 12.f);
	const FVector HouseBackpackCenter(260.f, 165.f, 23.f);
	const FVector HouseFridgeHinge(70.f, 459.f, 100.f);
	const FVector HouseFridgeClosedCenter(70.f, 495.f, 100.f);
	const FVector HouseFridgeHandleHinge(70.f, 459.f, 128.f);
	const FVector HouseFridgeHandleClosedCenter(73.5f, 521.f, 128.f);
	const FVector HouseFrontDoorHinge(652.f, -7.f, 114.f);
	const FVector HouseFrontDoorClosedCenter(720.f, -7.f, 114.f);
	const float HouseFridgeBoxXRotation = -100.f;
	const float HouseFrontDoorAngle = -100.f;
	const float HouseOutroFadeDuration = 5.0f;

	struct FSchoolCutsceneShot
	{
		float Duration;
		int32 TextureIndex;
	};
	// Sum of durations = 56.0 s, matching the piano cue and its final bell at 50.0 s.
	const FSchoolCutsceneShot SchoolCutsceneShots[] = {
		{7.0f, 0},
		{6.0f, 1},
		{6.5f, 2},
		{7.5f, 3},
		{4.0f, 4},
		{0.4f, 5},
		{4.6f, 6},
		{8.0f, 7},
		{6.0f, 8},
		{6.0f, 9},
	};
	const int32 SchoolCutsceneShotCount = UE_ARRAY_COUNT(SchoolCutsceneShots);
	const float SchoolCutsceneTotalDuration = 56.0f;

	struct FSchoolCutsceneCaptionCue
	{
		float Start;
		float End;
		const TCHAR* Text;
	};
	// First-person monologue, timed against the ten picture cuts.  The blink and
	// the final bell deliberately have no text at all.
	const FSchoolCutsceneCaptionCue SchoolCutsceneCaptions[] = {
		{0.0f, 7.0f, TEXT("каждый день — одно и то же...")},
		{7.0f, 13.0f, TEXT("люди... они все похожи друг на друга...")},
		{13.0f, 19.5f, TEXT("мне дискомфортно среди них...")},
		{19.5f, 20.1f, TEXT("но...")},
		{20.1f, 22.7f, TEXT("всякий раз когда мне грустно, приходит он.")},
		{22.7f, 23.6f, TEXT("слендер.")},
		{23.6f, 25.4f, TEXT("он пришёл ко мне в школу...")},
		{25.4f, 27.5f, TEXT("ну хоть он про меня не забывает.")},
		{27.5f, 31.0f, TEXT("но я не ожидал увидеть его здесь. вдруг его кто-то увидит...")},
		{31.4f, 36.0f, TEXT("но стоило мне отвернуться на секунду, как с него и след простыл...")},
		{36.0f, 44.0f, TEXT("как только учитель сказал, что урок окончен, я быстро побежал на улицу!")},
		{44.0f, 46.8f, TEXT("но его там правда не было...")},
		{46.8f, 50.0f, TEXT("я уверен, что мне не показалось. я найду его.")},
	};

	struct FHouseKit
	{
		UWorld* World = nullptr;
		UStaticMesh* Cube = nullptr;
		UStaticMesh* Cylinder = nullptr;
		UStaticMesh* Sphere = nullptr;

		AStaticMeshActor* Make(UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Center,
			const FVector& Scale, const FRotator& Rot, bool bCollide, bool bShadow)
		{
			if (!World || !Mesh) { return nullptr; }
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			P.ObjectFlags |= RF_Transient;
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(
				AStaticMeshActor::StaticClass(), FTransform(Rot, Center), P);
			if (!A) { return nullptr; }
			UStaticMeshComponent* C = A->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Mesh);
			if (Mat) { C->SetMaterial(0, Mat); }
			C->SetCastShadow(bShadow);
			if (bCollide)
			{
				C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				C->SetCollisionProfileName(TEXT("BlockAll"));
			}
			else
			{
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			A->SetActorScale3D(Scale);
			return A;
		}

		AStaticMeshActor* Box(float CX, float CY, float CZ, float SX, float SY, float SZ,
			UMaterialInterface* Mat, bool bCollide = true, bool bShadow = true,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cube, Mat, FVector(CX, CY, CZ), FVector(SX, SY, SZ) / 100.f, Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Cyl(float CX, float CY, float CZ, float Radius, float Height,
			UMaterialInterface* Mat, bool bCollide = true, bool bShadow = true,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cylinder, Mat, FVector(CX, CY, CZ),
				FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f), Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Ball(float CX, float CY, float CZ, float RX, float RY, float RZ,
			UMaterialInterface* Mat, bool bCollide = true, bool bShadow = true,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Sphere, Mat, FVector(CX, CY, CZ),
				FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f), Rot, bCollide, bShadow);
		}
	};

	struct FHouseMats
	{
		UMaterialInterface* White = nullptr;
		UMaterialInterface* Cloud = nullptr;
		UMaterialInterface* Mist = nullptr;
		UMaterialInterface* Plaster = nullptr;
		UMaterialInterface* Sage = nullptr;
		UMaterialInterface* Oak = nullptr;
		UMaterialInterface* Walnut = nullptr;
		UMaterialInterface* Birch = nullptr;
		UMaterialInterface* Tile = nullptr;
		UMaterialInterface* Carpet = nullptr;
		UMaterialInterface* Linen = nullptr;
		UMaterialInterface* Denim = nullptr;
		UMaterialInterface* Sofa = nullptr;
		UMaterialInterface* Rose = nullptr;
		UMaterialInterface* Steel = nullptr;
		UMaterialInterface* DarkMetal = nullptr;
		UMaterialInterface* Plastic = nullptr;
		UMaterialInterface* Glass = nullptr;
		UMaterialInterface* Grass = nullptr;
		UMaterialInterface* Asphalt = nullptr;
		UMaterialInterface* Sidewalk = nullptr;
		UMaterialInterface* Siding = nullptr;
		UMaterialInterface* Roof = nullptr;
		UMaterialInterface* Gold = nullptr;
		UMaterialInterface* Leather = nullptr;
		UMaterialInterface* Rug = nullptr;
		UMaterialInterface* Plant = nullptr;
		UMaterialInterface* Ceramic = nullptr;
		UMaterialInterface* Peach = nullptr;
		UMaterialInterface* Bulb = nullptr;
		UMaterialInterface* Water = nullptr;
		UMaterialInterface* Terracotta = nullptr;
		UMaterialInterface* BookRed = nullptr;
		UMaterialInterface* BookBlue = nullptr;
		UMaterialInterface* FruitOrange = nullptr;
		UMaterialInterface* FruitGreen = nullptr;
		UMaterialInterface* Bread = nullptr;
		UMaterialInterface* Screen = nullptr;
		UMaterialInterface* Butter = nullptr;
		UMaterialInterface* MirrorBase = nullptr;
	};

	struct FHouseBuildContext
	{
		FHouseKit K;
		FHouseMats M;
		TArray<TObjectPtr<AActor>>* Pickables = nullptr;
		TArray<TObjectPtr<AStaticMeshActor>>* MirrorPlanes = nullptr;
		TArray<FVector>* MirrorCenters = nullptr;
		TArray<FVector>* MirrorNormals = nullptr;
	};

	struct FHouseQuestSetup
	{
		TArray<AStaticMeshActor*> Textbooks;
		AStaticMeshActor* Backpack = nullptr;
		AStaticMeshActor* Board = nullptr;
		AStaticMeshActor* Knife = nullptr;
		AStaticMeshActor* Bread = nullptr;
		AStaticMeshActor* Butter = nullptr;
		AStaticMeshActor* Sandwich = nullptr;
		AStaticMeshActor* FridgeDoor = nullptr;
		AStaticMeshActor* FridgeHandle = nullptr;
		AStaticMeshActor* FrontDoor = nullptr;
	};

	void WallX(FHouseKit& K, float Y, float X0, float X1, float Thickness, float Height,
		UMaterialInterface* Mat, std::initializer_list<FVector2D> Gaps = {}, float DoorTop = HouseDoorH)
	{
		TArray<FVector2D> Ordered(Gaps);
		Ordered.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
		float Cursor = X0;
		for (const FVector2D& G : Ordered)
		{
			const float A = FMath::Clamp(G.X, X0, X1);
			const float B = FMath::Clamp(G.Y, X0, X1);
			if (B <= A) { continue; }
			if (A > Cursor)
			{
				K.Box((Cursor + A) * 0.5f, Y, Height * 0.5f, A - Cursor, Thickness, Height, Mat);
			}
			if (DoorTop < Height - 0.1f)
			{
				K.Box((A + B) * 0.5f, Y, (DoorTop + Height) * 0.5f, B - A, Thickness, Height - DoorTop, Mat);
			}
			Cursor = FMath::Max(Cursor, B);
		}
		if (Cursor < X1)
		{
			K.Box((Cursor + X1) * 0.5f, Y, Height * 0.5f, X1 - Cursor, Thickness, Height, Mat);
		}
	}

	void WallY(FHouseKit& K, float X, float Y0, float Y1, float Thickness, float Height,
		UMaterialInterface* Mat, std::initializer_list<FVector2D> Gaps = {}, float DoorTop = HouseDoorH)
	{
		TArray<FVector2D> Ordered(Gaps);
		Ordered.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
		float Cursor = Y0;
		for (const FVector2D& G : Ordered)
		{
			const float A = FMath::Clamp(G.X, Y0, Y1);
			const float B = FMath::Clamp(G.Y, Y0, Y1);
			if (B <= A) { continue; }
			if (A > Cursor)
			{
				K.Box(X, (Cursor + A) * 0.5f, Height * 0.5f, Thickness, A - Cursor, Height, Mat);
			}
			if (DoorTop < Height - 0.1f)
			{
				K.Box(X, (A + B) * 0.5f, (DoorTop + Height) * 0.5f, Thickness, B - A, Height - DoorTop, Mat);
			}
			Cursor = FMath::Max(Cursor, B);
		}
		if (Cursor < Y1)
		{
			K.Box(X, (Cursor + Y1) * 0.5f, Height * 0.5f, Thickness, Y1 - Cursor, Height, Mat);
		}
	}

	void WindowX(FHouseKit& K, UMaterialInterface* Glass, UMaterialInterface* Frame,
		float YFace, float XC, float Width, float Z0, float Z1)
	{
		K.Box(XC, YFace, (Z0 + Z1) * 0.5f, Width, 1.0f, Z1 - Z0, Glass, false, false);
		K.Box(XC - Width * 0.5f - 4.f, YFace, (Z0 + Z1) * 0.5f, 8.f, 3.f, Z1 - Z0 + 16.f, Frame, false, false);
		K.Box(XC + Width * 0.5f + 4.f, YFace, (Z0 + Z1) * 0.5f, 8.f, 3.f, Z1 - Z0 + 16.f, Frame, false, false);
		K.Box(XC, YFace, Z0 - 4.f, Width + 16.f, 3.f, 8.f, Frame, false, false);
		K.Box(XC, YFace, Z1 + 4.f, Width + 16.f, 3.f, 8.f, Frame, false, false);
		K.Box(XC, YFace, (Z0 + Z1) * 0.5f, 3.f, 3.f, Z1 - Z0, Frame, false, false);
		K.Box(XC, YFace, (Z0 + Z1) * 0.5f, Width, 3.f, 3.f, Frame, false, false);
		K.Box(XC + Width * 0.2f, YFace, (Z0 + Z1) * 0.5f, 2.f, 3.f, Z1 - Z0, Frame, false, false);
		K.Box(XC - Width * 0.2f, YFace, (Z0 + Z1) * 0.5f, 2.f, 3.f, Z1 - Z0, Frame, false, false);
	}

	void WindowY(FHouseKit& K, UMaterialInterface* Glass, UMaterialInterface* Frame,
		float XFace, float YC, float Width, float Z0, float Z1)
	{
		K.Box(XFace, YC, (Z0 + Z1) * 0.5f, 1.0f, Width, Z1 - Z0, Glass, false, false);
		K.Box(XFace, YC - Width * 0.5f - 4.f, (Z0 + Z1) * 0.5f, 3.f, 8.f, Z1 - Z0 + 16.f, Frame, false, false);
		K.Box(XFace, YC + Width * 0.5f + 4.f, (Z0 + Z1) * 0.5f, 3.f, 8.f, Z1 - Z0 + 16.f, Frame, false, false);
		K.Box(XFace, YC, Z0 - 4.f, 3.f, Width + 16.f, 8.f, Frame, false, false);
		K.Box(XFace, YC, Z1 + 4.f, 3.f, Width + 16.f, 8.f, Frame, false, false);
		K.Box(XFace, YC, (Z0 + Z1) * 0.5f, 3.f, 3.f, Z1 - Z0, Frame, false, false);
		K.Box(XFace, YC, (Z0 + Z1) * 0.5f, 3.f, Width, 3.f, Frame, false, false);
	}

	APointLight* AddPointLight(UWorld* World, const FVector& Location, const FLinearColor& Color,
		float Intensity, float Radius)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.ObjectFlags |= RF_Transient;
		APointLight* L = World->SpawnActor<APointLight>(
			APointLight::StaticClass(), FTransform(FRotator::ZeroRotator, Location), P);
		if (L)
		{
			if (UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent()))
			{
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensityUnits(ELightUnits::Candelas);
				C->SetIntensity(Intensity * 0.18f);
				C->SetLightColor(Color, false);
				C->SetAttenuationRadius(Radius);
				C->SetSourceRadius(10.f);
				C->SetCastShadows(false);
			}
		}
		return L;
	}

	UMaterialInterface* LoadStoryMat(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/NWS/Story/%s.%s"), Name, Name);
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Mat)
		{
			UE_LOG(LogNWS, Warning, TEXT("NWS HOUSE: material missing: %s"), Name);
		}
		return Mat;
	}

	void BuildNeighborhoodSky(FHouseKit& K)
	{
		UWorld* World = K.World;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.ObjectFlags |= RF_Transient;
		World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, P);
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FTransform(FRotator(-36.f, 28.f, 0.f), FVector(0.f, 0.f, 3000.f)), P))
		{
			if (UDirectionalLightComponent* L = Sun->FindComponentByClass<UDirectionalLightComponent>())
			{
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensity(1.8f);
				L->SetLightColor(FLinearColor(1.f, 0.955f, 0.88f), false);
				L->SetAtmosphereSunLight(true);
				L->SetCastShadows(true);
			}
		}
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, P))
		{
			if (USkyLightComponent* S = Sky->GetLightComponent())
			{
				S->SetMobility(EComponentMobility::Movable);
				S->SetRealTimeCapture(true);
				S->SetIntensity(0.50f);
				S->SetLowerHemisphereColor(FLinearColor(0.68f, 0.76f, 0.9f, 1.f));
				S->RecaptureSky();
			}
		}
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
			AExponentialHeightFog::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -20.f)), P))
		{
			if (UExponentialHeightFogComponent* F = Fog->GetComponent())
			{
				F->SetMobility(EComponentMobility::Movable);
				F->SetFogDensity(0.006f);
				F->SetFogHeightFalloff(0.10f);
				F->SetFogMaxOpacity(0.45f);
				F->SetStartDistance(2500.f);
				F->SetFogInscatteringColor(FLinearColor(0.64f, 0.76f, 0.94f, 1.f));
			}
		}
		if (APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(
			APostProcessVolume::StaticClass(), FTransform::Identity, P))
		{
			PP->bUnbound = true;
			PP->Priority = 1.f;
			FPostProcessSettings& S = PP->Settings;
			S.bOverride_VignetteIntensity = true;
			S.VignetteIntensity = 0.18f;
			S.bOverride_BloomIntensity = true;
			S.BloomIntensity = 0.42f;
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = 0.0f;
			S.bOverride_FilmGrainIntensity = true;
			S.FilmGrainIntensity = 0.05f;
		}
	}
}

namespace
{
	void BuildHouseShell(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;

		// A generous lawn under the whole block (top at z = -2); the house floor is at z = 0.
		K.Box(0.f, -500.f, -14.f, 9000.f, 7200.f, 24.f, M.Grass);
		K.Box(800.f, 575.f, -10.f, 1620.f, 1160.f, 20.f, M.Oak);

		// Floors of the individual rooms (non-colliding finish over the oak base).
		K.Box(1051.f, 210.f, 0.45f, 488.f, 412.f, 0.9f, M.Carpet, false, false);
		K.Box(1450.f, 208.f, 0.45f, 282.f, 412.f, 0.9f, M.Tile, false, false);
		K.Box(920.f, 535.f, 0.45f, 222.f, 212.f, 0.9f, M.Tile, false, false);
		K.Box(397.f, 785.f, 0.45f, 786.f, 716.f, 0.9f, M.Tile, false, false);
		K.Box(650.f, 250.f, 0.55f, 140.f, 330.f, 1.1f, M.Rug, false, false);

		// Outer walls and the interior partitions, with real openings at every doorway.
		WallX(K, -7.f, -14.f, 1614.f, 14.f, HouseWallH, M.Plaster, {{650.f, 790.f}}, 230.f);
		WallX(K, 1157.f, -14.f, 1614.f, 14.f, HouseWallH, M.Plaster, {{330.f, 540.f}}, 230.f);
		WallY(K, -7.f, -14.f, 1164.f, 14.f, HouseWallH, M.Plaster);
		WallY(K, 1607.f, -14.f, 1164.f, 14.f, HouseWallH, M.Plaster);
		WallY(K, 500.f, 0.f, 420.f, 12.f, HouseWallH, M.Plaster, {{315.f, 405.f}});
		WallY(K, 800.f, 0.f, 420.f, 12.f, HouseWallH, M.Plaster, {{315.f, 405.f}});
		WallX(K, 420.f, 0.f, 500.f, 12.f, HouseWallH, M.Plaster);
		WallX(K, 420.f, 800.f, 1300.f, 12.f, HouseWallH, M.Plaster);
		WallX(K, 420.f, 1300.f, 1600.f, 12.f, HouseWallH, M.Plaster, {{1390.f, 1470.f}});
		WallY(K, 1300.f, 0.f, 420.f, 12.f, HouseWallH, M.Plaster);
		WallY(K, 800.f, 420.f, 650.f, 12.f, HouseWallH, M.Plaster, {{505.f, 590.f}});
		WallY(K, 800.f, 650.f, 1150.f, 12.f, HouseWallH, M.Plaster, {{770.f, 1000.f}}, 230.f);
		WallY(K, 1040.f, 420.f, 650.f, 12.f, HouseWallH, M.Plaster);
		WallX(K, 650.f, 800.f, 1040.f, 12.f, HouseWallH, M.Plaster);

		// Accent panels.
		K.Box(250.f, 412.5f, 135.f, 492.f, 1.2f, 268.f, M.Sage, false, false);
		K.Box(1200.f, 1149.3f, 135.f, 460.f, 1.2f, 268.f, M.Sage, false, false);
		K.Box(1450.f, 420.8f, 135.f, 180.f, 1.2f, 268.f, M.Sage, false, false);

		// Ceiling and a low modern roof; both let daylight into the rooms.
		K.Box(800.f, 575.f, 276.f, 1620.f, 1160.f, 12.f, M.Plaster, false, false);
		K.Box(800.f, 575.f, 300.f, 1760.f, 1300.f, 26.f, M.Roof, false, false);
		K.Box(800.f, -72.f, 296.f, 1780.f, 20.f, 20.f, M.White, false, false);
		K.Box(800.f, 1222.f, 296.f, 1780.f, 20.f, 20.f, M.White, false, false);
		K.Box(-72.f, 575.f, 296.f, 20.f, 1310.f, 20.f, M.White, false, false);
		K.Box(1672.f, 575.f, 296.f, 20.f, 1310.f, 20.f, M.White, false, false);

		// Full-height windows on the inner and outer faces of the outer walls.
		for (float YFace : {0.6f, -14.6f})
		{
			WindowX(K, M.Glass, M.White, YFace, 350.f, 190.f, 100.f, 215.f);
			WindowX(K, M.Glass, M.White, YFace, 1060.f, 200.f, 145.f, 225.f);
			WindowX(K, M.Glass, M.White, YFace, 575.f, 80.f, 90.f, 215.f);
			WindowX(K, M.Glass, M.White, YFace, 1450.f, 100.f, 140.f, 215.f);
		}
		for (float YFace : {1150.4f, 1164.6f})
		{
			WindowX(K, M.Glass, M.White, YFace, 165.f, 160.f, 140.f, 220.f);
			WindowX(K, M.Glass, M.White, YFace, 1360.f, 280.f, 90.f, 220.f);
		}
		for (float XFace : {1599.4f, 1614.6f})
		{
			WindowY(K, M.Glass, M.White, XFace, 1010.f, 190.f, 90.f, 220.f);
		}
		WindowY(K, M.Glass, M.White, 0.6f, 1040.f, 180.f, 140.f, 220.f);

		// White ceiling rose and wall trim accents.
		K.Box(800.f, 575.f, 269.5f, 1400.f, 1000.f, 1.f, M.White, false, false);

		// The front door leaf itself is created by BuildSchoolQuestProps so it can
		// stay closed and be opened from the quest. Keep the white frame here.
		K.Box(644.f, 1.5f, 115.f, 9.f, 5.f, 232.f, M.White, false, false);
		K.Box(796.f, 1.5f, 115.f, 9.f, 5.f, 232.f, M.White, false, false);
		K.Box(720.f, 1.5f, 231.f, 161.f, 5.f, 9.f, M.White, false, false);

		// Back sliding-door frame.
		K.Box(327.f, 1147.f, 115.f, 8.f, 9.f, 232.f, M.White, false, false);
		K.Box(543.f, 1147.f, 115.f, 8.f, 9.f, 232.f, M.White, false, false);
		K.Box(435.f, 1147.f, 232.f, 225.f, 9.f, 8.f, M.White, false, false);
	}

	void FurnishSarmatRoom(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		// Bed with a walnut frame, soft bedding and two lamps on the nightstands.
		B(150.f, 290.f, 20.f, 166.f, 218.f, 40.f, M.Walnut);
		B(150.f, 290.f, 47.f, 154.f, 206.f, 14.f, M.Linen, false);
		B(150.f, 250.f, 56.f, 158.f, 160.f, 6.f, M.Denim, false);
		B(150.f, 405.f, 65.f, 176.f, 10.f, 130.f, M.Walnut);
		B(112.f, 370.f, 63.f, 64.f, 38.f, 14.f, M.Linen, false, true, FRotator(0.f, -4.f, 0.f));
		B(188.f, 370.f, 63.f, 64.f, 38.f, 14.f, M.Linen, false, true, FRotator(0.f, 4.f, 0.f));
		B(188.f, 352.f, 73.f, 44.f, 27.f, 12.f, M.Rose, false);
		for (float X : {42.f, 258.f})
		{
			B(X, 365.f, 30.f, 44.f, 44.f, 60.f, M.Walnut);
			B(X, 365.f, 52.f, 39.f, 39.f, 2.f, M.Birch, false);
			B(X, 365.f, 63.f, 26.f, 26.f, 6.f, M.Birch, false);
			B(X, 365.f, 69.f, 36.f, 5.f, 2.f, M.DarkMetal, false);
			CY(X, 365.f, 70.f, 6.f, 10.f, M.DarkMetal, false, true);
			CY(X, 365.f, 84.f, 1.8f, 18.f, M.DarkMetal, false, false);
			CY(X, 365.f, 97.f, 13.f, 16.f, M.Peach, false, false);
			BA(X, 365.f, 95.f, 4.5f, 4.5f, 4.5f, M.Bulb, false, false);
		}
		// A pair of slippers by the bed.
		B(312.f, 360.f, 2.1f, 14.f, 28.f, 4.f, M.Sofa, false, true, FRotator(0.f, 12.f, 0.f));
		B(330.f, 354.f, 2.1f, 14.f, 28.f, 4.f, M.Sofa, false, true, FRotator(0.f, 8.f, 0.f));

		// Rug.
		B(342.f, 250.f, 1.1f, 200.f, 180.f, 1.2f, M.Rug, false, false);

		// Wardrobe on the west wall.
		B(36.f, 125.f, 110.f, 64.f, 170.f, 220.f, M.Walnut);
		B(68.5f, 91.f, 113.f, 1.4f, 68.f, 190.f, M.Birch, false, false);
		B(68.5f, 159.f, 113.f, 1.4f, 68.f, 190.f, M.Birch, false, false);
		BA(70.f, 116.f, 113.f, 2.f, 2.f, 5.f, M.Gold, false, false);
		BA(70.f, 134.f, 113.f, 2.f, 2.f, 5.f, M.Gold, false, false);
		B(36.f, 125.f, 223.f, 70.f, 176.f, 6.f, M.Birch);

		// A large clear wall mirror on the east wall. The dresser is moved to the
		// opposite wall so nothing can block the reflection of the room.
		AStaticMeshActor* Mirror = B(493.f, 232.f, 165.f, 2.4f, 116.f, 142.f, M.MirrorBase, false, false);
		if (C.MirrorPlanes) { C.MirrorPlanes->Add(Mirror); }
		if (C.MirrorCenters) { C.MirrorCenters->Add(FVector(493.f, 232.f, 165.f)); }
		if (C.MirrorNormals) { C.MirrorNormals->Add(FVector(-1.f, 0.f, 0.f)); }
		B(491.5f, 232.f, 238.f, 3.2f, 130.f, 6.f, M.Gold, false, false);
		B(491.5f, 232.f, 92.f, 3.2f, 130.f, 6.f, M.Gold, false, false);
		B(491.5f, 172.f, 165.f, 3.2f, 6.f, 150.f, M.Gold, false, false);
		B(491.5f, 292.f, 165.f, 3.2f, 6.f, 150.f, M.Gold, false, false);

		// Dresser, drawers and small things to pick up on the wall left of the desk.
		B(150.f, 45.f, 41.f, 140.f, 62.f, 82.f, M.Walnut);
		for (int i = 0; i < 3; ++i)
		{
			B(150.f, 76.5f, 20.f + i * 22.f, 126.f, 1.4f, 18.f, M.Birch, false, false);
			BA(94.f, 78.2f, 20.f + i * 22.f, 2.f, 2.f, 2.f, M.Gold, false, false);
			BA(206.f, 78.2f, 20.f + i * 22.f, 2.f, 2.f, 2.f, M.Gold, false, false);
		}
		B(150.f, 45.f, 83.5f, 145.f, 67.f, 3.f, M.Birch);
		Pick(CY(138.f, 43.f, 91.f, 4.f, 12.f, M.Rose, false, true));
		Pick(CY(154.f, 52.f, 90.f, 3.2f, 10.f, M.Gold, false, true));
		Pick(B(190.f, 55.f, 90.5f, 20.f, 14.f, 11.f, M.BookRed, false, true, FRotator(0.f, 10.f, 0.f)));
		B(116.f, 46.f, 92.f, 14.f, 4.f, 16.f, M.Birch, false, false);
		B(116.f, 48.4f, 92.f, 10.f, 1.f, 12.f, M.Glass, false, false);

		// Desk, monitor, keyboard, desk lamp and a chair.
		B(360.f, 58.f, 73.f, 220.f, 68.f, 6.f, M.Birch);
		for (float X : {257.f, 463.f})
		{
			for (float Y : {30.f, 86.f})
			{
				B(X, Y, 35.f, 6.f, 6.f, 70.f, M.Walnut);
			}
		}
		B(360.f, 79.f, 118.f, 84.f, 5.f, 48.f, M.Plastic);
		B(360.f, 76.3f, 118.f, 76.f, 1.f, 41.f, M.Screen, false, false);
		B(360.f, 82.f, 84.f, 22.f, 10.f, 4.f, M.DarkMetal, false, false);
		B(360.f, 84.f, 79.f, 34.f, 18.f, 3.f, M.DarkMetal, false, false);
		B(360.f, 102.f, 78.7f, 72.f, 22.f, 3.f, M.Plastic, false, false);
		Pick(BA(408.f, 108.f, 79.7f, 6.f, 10.f, 3.f, M.Plastic, false, false));
		B(360.f, 127.f, 45.f, 52.f, 50.f, 6.f, M.Sofa);
		B(360.f, 153.f, 75.f, 52.f, 6.f, 56.f, M.Sofa);
		for (float X : {337.f, 383.f})
		{
			for (float Y : {105.f, 149.f})
			{
				CY(X, Y, 22.f, 2.f, 44.f, M.DarkMetal);
			}
		}
		// Desk lamp.
		CY(448.f, 46.f, 79.f, 8.f, 6.f, M.DarkMetal, false, true);
		CY(448.f, 46.f, 92.f, 1.6f, 22.f, M.DarkMetal);
		CY(448.f, 46.f, 106.f, 10.f, 11.f, M.Peach, false, true);
		BA(448.f, 46.f, 103.f, 4.f, 4.f, 4.f, M.Bulb);
		// Books, a notebook and a mug are all small enough to pick up.
		Pick(CY(434.f, 78.f, 82.4f, 5.5f, 11.f, M.Ceramic, false, true));

		// Ceiling fixture and warm practical lights.
		CY(250.f, 210.f, 265.f, 18.f, 4.f, M.DarkMetal);
		BA(250.f, 210.f, 254.f, 14.f, 14.f, 8.f, M.Peach);
		BA(250.f, 210.f, 247.f, 7.f, 7.f, 5.f, M.Bulb);
		AddPointLight(K.World, FVector(250.f, 210.f, 235.f), FLinearColor(1.f, 0.80f, 0.60f), 450.f, 780.f);
		AddPointLight(K.World, FVector(430.f, 76.f, 130.f), FLinearColor(1.f, 0.80f, 0.58f), 120.f, 340.f);
	}

	void FurnishHall(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		// Doormat and a slim console table on the west wall.
		B(718.f, 45.f, 1.1f, 150.f, 68.f, 1.4f, M.Carpet, false, false);
		B(530.f, 170.f, 81.f, 40.f, 126.f, 4.f, M.Birch);
		B(530.f, 170.f, 40.f, 34.f, 116.f, 3.f, M.Walnut);
		for (float Y : {112.f, 228.f})
		{
			for (float X : {514.f, 546.f})
			{
				B(X, Y, 40.f, 4.f, 4.f, 80.f, M.Walnut);
			}
		}
		// A bowl, brass keys and a wallet — small things to take.
		CY(530.f, 195.f, 88.f, 13.f, 6.f, M.Ceramic, false, true);
		Pick(B(517.f, 170.f, 85.4f, 10.f, 4.f, 1.6f, M.Gold, false, false, FRotator(0.f, 24.f, 0.f)));
		Pick(B(519.f, 158.f, 84.f, 16.f, 10.f, 4.f, M.Leather, false, true, FRotator(0.f, -8.f, 0.f)));
		// Vase with a small branch.
		CY(535.f, 218.f, 95.f, 6.f, 22.f, M.Sage, false, true);
		CY(535.f, 218.f, 118.f, 1.2f, 32.f, M.Plant, false, false);
		BA(528.f, 218.f, 130.f, 8.f, 6.f, 6.f, M.Plant, false, false);
		BA(542.f, 213.f, 125.f, 6.f, 6.f, 5.f, M.Plant, false, false);
		// Coat hooks on the hall wall.
		for (float Y : {95.f, 145.f, 195.f})
		{
			B(507.f, Y, 170.f, 4.f, 6.f, 12.f, M.DarkMetal, false, false);
			BA(507.f, Y, 168.f, 3.f, 3.f, 4.f, M.Gold, false, false);
		}
		// Two framed pictures on the east wall.
		B(793.f, 150.f, 156.f, 2.4f, 54.f, 72.f, M.Walnut, false, false);
		B(791.7f, 150.f, 156.f, 0.8f, 44.f, 62.f, M.BookBlue, false, false);
		B(793.f, 240.f, 156.f, 2.4f, 40.f, 54.f, M.Walnut, false, false);
		B(791.7f, 240.f, 156.f, 0.8f, 31.f, 44.f, M.Rose, false, false);

		CY(650.f, 210.f, 265.f, 15.f, 4.f, M.DarkMetal);
		BA(650.f, 210.f, 255.f, 12.f, 12.f, 7.f, M.Peach);
		BA(650.f, 210.f, 249.f, 6.f, 6.f, 4.f, M.Bulb);
		AddPointLight(K.World, FVector(650.f, 200.f, 235.f), FLinearColor(1.f, 0.81f, 0.61f), 300.f, 720.f);
	}

	void FurnishParentsRoom(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		B(1060.f, 117.f, 22.f, 218.f, 224.f, 44.f, M.Walnut);
		B(1060.f, 117.f, 50.f, 204.f, 212.f, 16.f, M.Linen, false);
		B(1060.f, 84.f, 59.f, 210.f, 150.f, 6.f, M.Sage, false);
		B(1060.f, 10.f, 68.f, 230.f, 12.f, 120.f, M.Walnut);
		B(1000.f, 45.f, 68.f, 68.f, 40.f, 16.f, M.Linen, false);
		B(1120.f, 45.f, 68.f, 68.f, 40.f, 16.f, M.Linen, false);
		B(1060.f, 58.f, 80.f, 44.f, 26.f, 14.f, M.Rose, false);
		C.Pickables->Add(B(1080.f, 91.f, 65.f, 28.f, 20.f, 5.f, M.BookRed, false, true, FRotator(0.f, 8.f, 0.f)));
		for (float X : {925.f, 1195.f})
		{
			B(X, 35.f, 29.f, 44.f, 44.f, 58.f, M.Walnut);
			CY(X, 35.f, 63.f, 6.f, 10.f, M.DarkMetal, false, true);
			CY(X, 35.f, 77.f, 1.8f, 18.f, M.DarkMetal);
			CY(X, 35.f, 90.f, 13.f, 16.f, M.Peach, false, false);
			BA(X, 35.f, 88.f, 4.5f, 4.5f, 4.5f, M.Bulb);
		}
		B(1060.f, 288.f, 1.1f, 280.f, 120.f, 1.2f, M.Rug, false, false);
		// Wardrobe.
		B(832.f, 145.f, 110.f, 50.f, 140.f, 220.f, M.Walnut);
		B(857.5f, 112.f, 113.f, 1.3f, 56.f, 188.f, M.Birch, false, false);
		B(857.5f, 178.f, 113.f, 1.3f, 56.f, 188.f, M.Birch, false, false);
		BA(859.f, 135.f, 113.f, 2.f, 2.f, 5.f, M.Gold, false, false);
		BA(859.f, 155.f, 113.f, 2.f, 2.f, 5.f, M.Gold, false, false);
		// Dresser with a television above it.
		B(1264.f, 230.f, 43.f, 56.f, 130.f, 86.f, M.Walnut);
		for (int i = 0; i < 3; ++i)
		{
			B(1235.2f, 230.f, 21.f + i * 23.f, 1.3f, 118.f, 19.f, M.Birch, false, false);
			BA(1233.f, 191.f, 21.f + i * 23.f, 2.f, 2.f, 2.f, M.Gold, false, false);
			BA(1233.f, 269.f, 21.f + i * 23.f, 2.f, 2.f, 2.f, M.Gold, false, false);
		}
		B(1264.f, 230.f, 87.f, 60.f, 136.f, 3.f, M.Birch, false);
		B(1292.f, 230.f, 160.f, 3.f, 114.f, 68.f, M.Plastic, false, false);
		B(1290.2f, 230.f, 160.f, 1.f, 105.f, 58.f, M.Screen, false, false);
		Pick(CY(1255.f, 275.f, 93.f, 3.6f, 11.f, M.Rose, false, true));
		B(1272.f, 268.f, 96.f, 18.f, 14.f, 15.f, M.Birch, false, false);
		B(1272.f, 260.8f, 97.f, 12.f, 1.f, 10.f, M.Glass, false, false);
		// Potted plant in the corner.
		CY(1250.f, 60.f, 17.f, 15.f, 34.f, M.Terracotta, false, true);
		CY(1250.f, 60.f, 70.f, 2.f, 70.f, M.Plant, false, false);
		BA(1250.f, 60.f, 100.f, 22.f, 18.f, 18.f, M.Plant, false, false);
		BA(1238.f, 60.f, 78.f, 13.f, 13.f, 10.f, M.Plant, false, false);
		BA(1262.f, 58.f, 84.f, 12.f, 12.f, 11.f, M.Plant, false, false);
		// Reading armchair.
		B(1208.f, 348.f, 25.f, 62.f, 62.f, 40.f, M.Leather);
		B(1208.f, 381.f, 68.f, 62.f, 12.f, 68.f, M.Leather);
		B(1180.f, 348.f, 54.f, 12.f, 62.f, 30.f, M.Leather);
		B(1236.f, 348.f, 54.f, 12.f, 62.f, 30.f, M.Leather);
		B(1208.f, 348.f, 48.f, 45.f, 46.f, 10.f, M.Rose, false);

		CY(1050.f, 210.f, 265.f, 18.f, 4.f, M.DarkMetal);
		BA(1050.f, 210.f, 254.f, 14.f, 14.f, 8.f, M.Peach);
		BA(1050.f, 210.f, 247.f, 7.f, 7.f, 5.f, M.Bulb);
		AddPointLight(K.World, FVector(1050.f, 200.f, 235.f), FLinearColor(1.f, 0.80f, 0.60f), 420.f, 780.f);
	}

	void FurnishBathroom(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };
		// Tiled wainscot panels (kept clear of the doorway).
		B(1306.6f, 210.f, 76.f, 1.0f, 408.f, 152.f, M.Tile, false, false);
		B(1593.4f, 210.f, 76.f, 1.0f, 408.f, 152.f, M.Tile, false, false);
		B(1450.f, 0.6f, 76.f, 286.f, 1.0f, 152.f, M.Tile, false, false);
		B(1350.f, 414.2f, 76.f, 88.f, 1.0f, 152.f, M.Tile, false, false);
		B(1532.f, 414.2f, 76.f, 124.f, 1.0f, 152.f, M.Tile, false, false);

		// Bathtub against the east wall.
		B(1544.f, 126.f, 29.f, 90.f, 208.f, 58.f, M.Ceramic);
		B(1544.f, 126.f, 59.f, 72.f, 184.f, 2.f, M.Water, false, false);
		B(1544.f, 115.f, 61.f, 5.f, 155.f, 1.5f, M.Steel, false, false);
		CY(1575.f, 34.f, 72.f, 3.f, 22.f, M.Steel, false, true);
		B(1567.f, 34.f, 83.f, 22.f, 5.f, 5.f, M.Steel, false, false);
		BA(1544.f, 80.f, 66.f, 6.f, 8.f, 6.f, M.FruitOrange, false, true); // rubber duck

		// Vanity with a vessel sink and a reflective mirror on the west wall.
		B(1334.f, 315.f, 42.f, 54.f, 124.f, 84.f, M.Walnut);
		B(1334.f, 315.f, 86.f, 58.f, 130.f, 4.f, M.Tile);
		CY(1334.f, 315.f, 92.f, 22.f, 9.f, M.Ceramic, false, true);
		CY(1317.f, 315.f, 105.f, 2.f, 24.f, M.Steel, false, true);
		B(1326.f, 315.f, 116.f, 20.f, 4.f, 4.f, M.Steel, false, false);
		B(1318.f, 274.f, 114.f, 12.f, 4.f, 4.f, M.Steel, false, false);
		B(1318.f, 356.f, 114.f, 12.f, 4.f, 4.f, M.Steel, false, false);
		B(1319.f, 274.f, 102.f, 8.f, 8.f, 12.f, M.Gold, false, false);
		B(1319.f, 356.f, 102.f, 8.f, 8.f, 12.f, M.Gold, false, false);
		AStaticMeshActor* Mirror = B(1307.2f, 315.f, 166.f, 2.4f, 95.f, 105.f, M.MirrorBase, false, false);
		if (C.MirrorPlanes) { C.MirrorPlanes->Add(Mirror); }
		if (C.MirrorCenters) { C.MirrorCenters->Add(FVector(1307.2f, 315.f, 166.f)); }
		if (C.MirrorNormals) { C.MirrorNormals->Add(FVector(1.f, 0.f, 0.f)); }
		B(1308.2f, 315.f, 221.5f, 3.f, 108.f, 6.f, M.Gold, false, false);
		B(1308.2f, 315.f, 110.5f, 3.f, 108.f, 6.f, M.Gold, false, false);
		B(1308.2f, 264.5f, 166.f, 3.f, 6.f, 112.f, M.Gold, false, false);
		B(1308.2f, 365.5f, 166.f, 3.f, 6.f, 112.f, M.Gold, false, false);
		Pick(CY(1350.f, 282.f, 95.f, 3.5f, 13.f, M.Rose, false, true));
		CY(1349.f, 346.f, 93.f, 5.f, 10.f, M.Glass, false, true);
		B(1349.f, 341.f, 103.f, 2.f, 2.f, 18.f, M.Birch, false, false);
		B(1349.f, 351.f, 103.f, 2.f, 2.f, 18.f, M.Rose, false, false);
		// Towel radiator on the east wall.
		B(1592.f, 335.f, 132.f, 6.f, 86.f, 4.f, M.Steel, false, true);
		B(1590.f, 335.f, 121.f, 5.f, 42.f, 52.f, M.Linen, false, true);
		B(1589.5f, 380.f, 99.f, 5.f, 36.f, 60.f, M.Rose, false, true);
		B(1485.f, 160.f, 1.3f, 76.f, 100.f, 1.6f, M.Linen, false, false);

		CY(1450.f, 210.f, 265.f, 16.f, 4.f, M.DarkMetal);
		BA(1450.f, 210.f, 255.f, 12.f, 12.f, 7.f, M.Peach);
		BA(1450.f, 210.f, 249.f, 6.f, 6.f, 4.f, M.Bulb);
		AddPointLight(K.World, FVector(1450.f, 210.f, 235.f), FLinearColor(0.90f, 0.95f, 1.f), 380.f, 720.f);
	}

	void FurnishToilet(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		// Toilet.
		B(968.f, 438.f, 66.f, 46.f, 18.f, 48.f, M.Ceramic);
		B(968.f, 438.f, 91.f, 48.f, 20.f, 4.f, M.Ceramic, false);
		CY(968.f, 474.f, 20.f, 20.f, 40.f, M.Ceramic);
		CY(968.f, 474.f, 43.f, 23.f, 5.f, M.Ceramic, false, true);
		B(968.f, 476.f, 12.f, 30.f, 40.f, 24.f, M.Ceramic);
		// Wall-hung basin and cabinet on the east wall.
		B(1016.f, 552.f, 43.f, 30.f, 52.f, 86.f, M.Walnut);
		B(1016.f, 552.f, 84.f, 34.f, 56.f, 4.f, M.Ceramic);
		CY(1016.f, 552.f, 89.f, 15.f, 7.f, M.Tile, false, true);
		CY(1028.f, 552.f, 99.f, 2.f, 20.f, M.Steel, false, true);
		B(1020.f, 552.f, 108.f, 16.f, 4.f, 4.f, M.Steel, false, false);
		B(1030.f, 505.f, 75.f, 5.f, 18.f, 14.f, M.Steel, false, false);
		CY(1027.f, 505.f, 75.f, 5.f, 13.f, M.Linen, false, false, FRotator(0.f, 0.f, 90.f));
		C.Pickables->Add(CY(1021.f, 580.f, 98.f, 3.4f, 13.f, M.Sage, false, true));
		B(900.f, 540.f, 1.3f, 72.f, 58.f, 1.6f, M.Carpet, false, false);
		CY(920.f, 535.f, 265.f, 13.f, 4.f, M.DarkMetal);
		BA(920.f, 535.f, 255.f, 10.f, 10.f, 6.f, M.Peach);
		BA(920.f, 535.f, 249.f, 5.f, 5.f, 4.f, M.Bulb);
		AddPointLight(K.World, FVector(920.f, 535.f, 230.f), FLinearColor(0.92f, 0.96f, 1.f), 220.f, 520.f);
	}

	void FurnishKitchen(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		// Refrigerator body and its hinged door are built by BuildSchoolQuestProps.

		// West wall run of lower cabinets and drawers.
		B(35.f, 797.f, 44.f, 68.f, 494.f, 88.f, M.Sage);
		B(35.f, 797.f, 95.f, 74.f, 500.f, 6.f, M.Ceramic);
		B(0.8f, 797.f, 126.f, 1.4f, 490.f, 62.f, M.Tile, false, false);
		B(19.f, 820.f, 198.f, 38.f, 440.f, 64.f, M.Sage);
		for (float Y : {681.f, 819.f, 957.f})
		{
			B(38.4f, Y, 194.f, 1.3f, 128.f, 54.f, M.Birch, false, false);
			BA(40.f, Y - 55.f, 190.f, 2.f, 2.f, 2.f, M.Gold, false, false);
		}
		for (float Y : {591.f, 674.f, 757.f, 840.f, 923.f, 1006.f})
		{
			B(70.2f, Y, 45.f, 1.3f, 76.f, 74.f, M.Birch, false, false);
			B(70.2f, Y, 80.f, 1.3f, 76.f, 12.f, M.Birch, false, false);
			BA(72.f, Y, 80.f, 2.f, 4.f, 2.f, M.Gold, false, false);
			BA(72.f, Y + 28.f, 35.f, 2.f, 2.f, 2.f, M.Gold, false, false);
		}

		// Sink run on the back wall, left of the sliding door.
		B(164.f, 1108.f, 44.f, 314.f, 66.f, 88.f, M.Sage);
		B(164.f, 1106.f, 95.f, 320.f, 72.f, 6.f, M.Ceramic);
		B(164.f, 1142.4f, 125.f, 310.f, 1.3f, 56.f, M.Tile, false, false);
		B(160.f, 1105.f, 96.4f, 70.f, 40.f, 2.4f, M.DarkMetal, false, false);
		B(160.f, 1116.f, 99.f, 64.f, 28.f, 2.f, M.Steel, false, false);
		CY(160.f, 1126.f, 112.f, 3.f, 24.f, M.Steel, false, true);
		B(160.f, 1112.f, 124.f, 4.f, 28.f, 4.f, M.Steel, false, false);
		// Dishwasher panel and handle.
		B(252.f, 1074.f, 44.f, 58.f, 1.6f, 78.f, M.Steel, false, false);
		B(252.f, 1072.8f, 75.f, 48.f, 2.f, 3.f, M.DarkMetal, false, false);
		// Dish soap and a sponge.
		Pick(CY(218.f, 1092.f, 107.f, 4.f, 14.f, M.FruitGreen, false, true));
		Pick(B(192.f, 1093.f, 100.f, 12.f, 7.f, 3.f, M.Peach, false, true, FRotator(0.f, 12.f, 0.f)));

		// Range, oven door and range hood on the back wall.
		B(620.f, 1106.f, 45.f, 78.f, 68.f, 90.f, M.Steel);
		B(620.f, 1071.f, 47.f, 72.f, 2.f, 58.f, M.DarkMetal, false, false);
		B(620.f, 1069.2f, 72.f, 62.f, 3.f, 3.f, M.Steel, false, false);
		B(620.f, 1106.f, 91.f, 80.f, 70.f, 4.f, M.Plastic, false, false);
		for (float X : {596.f, 644.f})
		{
			for (float Y : {1089.f, 1121.f})
			{
				CY(X, Y, 94.f, 11.f, 1.4f, M.DarkMetal, false, false);
			}
		}
		B(620.f, 1118.f, 210.f, 100.f, 43.f, 14.f, M.Steel, false, true);
		B(620.f, 1134.f, 244.f, 30.f, 22.f, 54.f, M.Steel, false, false);
		// Right-hand cabinet and upper cupboard.
		B(730.f, 1108.f, 44.f, 128.f, 66.f, 88.f, M.Sage);
		B(730.f, 1106.f, 95.f, 134.f, 72.f, 6.f, M.Ceramic);
		B(730.f, 1142.4f, 125.f, 128.f, 1.3f, 56.f, M.Tile, false, false);
		B(730.f, 1126.f, 198.f, 128.f, 30.f, 64.f, M.Sage);
		B(730.f, 1110.4f, 194.f, 116.f, 1.3f, 54.f, M.Birch, false, false);
		BA(730.f, 1111.f, 190.f, 2.f, 2.f, 2.f, M.Gold, false, false);
		B(730.f, 1074.f, 44.f, 118.f, 1.3f, 74.f, M.Birch, false, false);
		BA(730.f, 1072.5f, 72.f, 3.f, 2.f, 2.f, M.Gold, false, false);
		// A utensil crock next to the range.
		CY(690.f, 1082.f, 108.f, 7.f, 20.f, M.DarkMetal, false, true);
		B(686.f, 1082.f, 123.f, 2.f, 2.f, 28.f, M.Birch, false, false, FRotator(0.f, 8.f, 8.f));
		B(694.f, 1085.f, 122.f, 2.f, 2.f, 26.f, M.Steel, false, false, FRotator(0.f, 14.f, -8.f));

		// Island with a stone top and three stools.
		B(335.f, 780.f, 46.f, 260.f, 100.f, 92.f, M.Sage);
		B(335.f, 780.f, 95.f, 276.f, 116.f, 8.f, M.Ceramic);
		for (float X : {265.f, 335.f, 405.f})
		{
			B(X, 831.f, 44.f, 62.f, 1.3f, 68.f, M.Birch, false, false);
			BA(X, 832.f, 70.f, 4.f, 2.f, 2.f, M.Gold, false, false);
			CY(X, 872.f, 67.f, 17.f, 5.f, M.Walnut, false, true);
			CY(X, 872.f, 34.f, 4.f, 62.f, M.DarkMetal);
			CY(X, 872.f, 6.f, 16.f, 3.f, M.DarkMetal);
			CY(X, 872.f, 24.f, 13.f, 2.f, M.DarkMetal);
		}
		// The island top is kept clear: the breakfast quest sets up its preparation station here.

		// Pendant lamps above the island.
		for (float X : {265.f, 335.f, 405.f})
		{
			CY(X, 780.f, 242.f, 0.9f, 52.f, M.DarkMetal);
			CY(X, 780.f, 214.f, 12.f, 14.f, M.Peach, false, false);
			BA(X, 780.f, 210.f, 5.f, 5.f, 5.f, M.Bulb);
		}
		AddPointLight(K.World, FVector(335.f, 780.f, 222.f), FLinearColor(1.f, 0.82f, 0.62f), 480.f, 900.f);
		AddPointLight(K.World, FVector(165.f, 1000.f, 230.f), FLinearColor(0.94f, 0.97f, 1.f), 220.f, 720.f);
	}

	void FurnishLivingDining(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		// Dining table in the nook.
		B(1270.f, 535.f, 76.f, 184.f, 105.f, 6.f, M.Walnut);
		for (float X : {1190.f, 1350.f})
		{
			for (float Y : {492.f, 578.f})
			{
				B(X, Y, 37.f, 7.f, 7.f, 74.f, M.Walnut);
			}
		}
		auto Chair = [&](float X, float Y, float BackDir)
		{
			B(X, Y, 44.f, 46.f, 46.f, 6.f, M.Walnut);
			B(X, Y + BackDir * 21.f, 72.f, 46.f, 6.f, 58.f, M.Walnut);
			B(X, Y + BackDir * 17.f, 49.5f, 38.f, 36.f, 4.f, M.Linen, false);
			for (float DX : {-17.f, 17.f})
			{
				for (float DY : {-17.f, 17.f})
				{
					CY(X + DX, Y + DY, 21.f, 2.f, 42.f, M.Walnut);
				}
			}
		};
		Chair(1206.f, 603.f, 1.f);
		Chair(1334.f, 603.f, 1.f);
		Chair(1206.f, 467.f, -1.f);
		Chair(1334.f, 467.f, -1.f);
		CY(1270.f, 535.f, 233.f, 1.1f, 66.f, M.DarkMetal);
		BA(1270.f, 535.f, 194.f, 24.f, 24.f, 14.f, M.Peach);
		BA(1270.f, 535.f, 188.f, 8.f, 8.f, 6.f, M.Bulb);
		// Simple place settings and a vase.
		for (float X : {1228.f, 1312.f})
		{
			for (float Y : {514.f, 556.f})
			{
				CY(X, Y, 80.5f, 13.f, 2.f, M.Ceramic, false, false);
				CY(X + 15.f, Y - 5.f, 85.f, 4.f, 10.f, M.Glass, false, false);
			}
		}
		CY(1270.f, 535.f, 91.f, 6.f, 24.f, M.Sage, false, true);
		for (float A : {0.f, 2.1f, 4.2f})
		{
			const float DX = FMath::Sin(A) * 8.f;
			const float DY = FMath::Cos(A) * 8.f;
			BA(1270.f + DX, 535.f + DY, 112.f, 6.f, 6.f, 6.f, M.Rose, false, false);
		}
		Pick(CY(1289.f, 559.f, 88.f, 4.2f, 10.f, M.Ceramic, false, true));
		AddPointLight(K.World, FVector(1270.f, 535.f, 182.f), FLinearColor(1.f, 0.80f, 0.58f), 300.f, 700.f);

		// Living room: rug, sofa facing the television, coffee table and armchair.
		B(1210.f, 870.f, 1.1f, 520.f, 330.f, 1.2f, M.Rug, false, false);
		B(1210.f, 770.f, 22.f, 280.f, 96.f, 44.f, M.Sofa);
		B(1210.f, 722.f, 75.f, 280.f, 22.f, 106.f, M.Sofa);
		B(1070.f, 770.f, 55.f, 22.f, 96.f, 32.f, M.Sofa);
		B(1350.f, 770.f, 55.f, 22.f, 96.f, 32.f, M.Sofa);
		B(1155.f, 778.f, 54.f, 104.f, 76.f, 18.f, M.Sofa, false);
		B(1265.f, 778.f, 54.f, 104.f, 76.f, 18.f, M.Sofa, false);
		B(1155.f, 736.f, 82.f, 96.f, 16.f, 52.f, M.Sofa, false);
		B(1265.f, 736.f, 82.f, 96.f, 16.f, 52.f, M.Sofa, false);
		B(1122.f, 742.f, 78.f, 28.f, 14.f, 28.f, M.Rose, false, true, FRotator(-12.f, 0.f, 0.f));
		B(1300.f, 742.f, 78.f, 28.f, 14.f, 28.f, M.BookBlue, false, true, FRotator(-10.f, 0.f, 0.f));
		B(1210.f, 1118.f, 28.f, 240.f, 55.f, 56.f, M.Walnut);
		B(1210.f, 1136.f, 155.f, 206.f, 6.f, 112.f, M.Plastic, false, false);
		B(1210.f, 1132.4f, 155.f, 194.f, 1.f, 98.f, M.Screen, false, false);
		B(1210.f, 1140.f, 155.f, 76.f, 3.f, 44.f, M.DarkMetal, false, false);
		B(1210.f, 1125.f, 62.f, 132.f, 12.f, 8.f, M.Plastic, false, false);
		// Coffee table.
		B(1210.f, 930.f, 43.f, 160.f, 90.f, 6.f, M.Walnut);
		for (float X : {1144.f, 1276.f})
		{
			for (float Y : {896.f, 964.f})
			{
				B(X, Y, 21.f, 6.f, 6.f, 42.f, M.Walnut);
			}
		}
		B(1210.f, 930.f, 17.f, 140.f, 70.f, 4.f, M.Birch, false);
		Pick(B(1164.f, 928.f, 47.f, 28.f, 22.f, 3.f, M.BookBlue, false, true, FRotator(0.f, 15.f, 0.f)));
		Pick(B(1240.f, 950.f, 47.2f, 5.f, 22.f, 3.f, M.Plastic, false, true, FRotator(0.f, -9.f, 0.f)));
		Pick(CY(1228.f, 906.f, 53.f, 5.5f, 11.f, M.Ceramic, false, true));
		Pick(CY(1178.f, 940.f, 51.5f, 4.7f, 12.f, M.Glass, false, true));
		// Leather armchair facing the coffee table.
		B(1460.f, 1000.f, 25.f, 62.f, 62.f, 40.f, M.Leather);
		B(1492.f, 1000.f, 70.f, 12.f, 62.f, 68.f, M.Leather);
		B(1460.f, 968.f, 54.f, 62.f, 12.f, 30.f, M.Leather);
		B(1460.f, 1032.f, 54.f, 62.f, 12.f, 30.f, M.Leather);
		B(1460.f, 1000.f, 48.f, 45.f, 46.f, 10.f, M.Rose, false);
		// Potted plant near the television and a slim bookshelf by the archway.
		CY(1090.f, 1100.f, 19.f, 16.f, 38.f, M.Terracotta);
		CY(1090.f, 1100.f, 78.f, 2.4f, 74.f, M.Plant);
		BA(1090.f, 1100.f, 108.f, 24.f, 22.f, 20.f, M.Plant, false, false);
		BA(1076.f, 1094.f, 82.f, 15.f, 14.f, 11.f, M.Plant, false, false);
		BA(1104.f, 1090.f, 88.f, 15.f, 14.f, 12.f, M.Plant, false, false);
		B(823.f, 1085.f, 91.f, 30.f, 92.f, 182.f, M.Walnut);
		for (int i = 0; i < 3; ++i)
		{
			B(823.f, 1085.f, 32.f + i * 52.f, 31.f, 93.f, 3.f, M.Birch, false, false);
			for (int j = 0; j < 5; ++j)
			{
				B(823.f, 1054.f + j * 15.f, 45.f + i * 52.f, 21.f, 5.f, 22.f + (j % 2) * 8.f,
					(j % 2) ? M.BookRed : M.BookBlue, false, false);
			}
		}
		// Floor lamp.
		CY(1535.f, 1090.f, 3.f, 15.f, 5.f, M.DarkMetal);
		CY(1535.f, 1090.f, 84.f, 2.f, 158.f, M.DarkMetal);
		CY(1535.f, 1090.f, 180.f, 22.f, 28.f, M.Peach, false, false);
		BA(1535.f, 1090.f, 177.f, 8.f, 8.f, 7.f, M.Bulb);
		AddPointLight(K.World, FVector(1210.f, 900.f, 238.f), FLinearColor(1.f, 0.81f, 0.61f), 460.f, 850.f);
		AddPointLight(K.World, FVector(1535.f, 1090.f, 172.f), FLinearColor(1.f, 0.76f, 0.53f), 200.f, 560.f);
	}

	void BuildExteriorAndBackyard(FHouseBuildContext& C)
	{
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto BA = [&](float x, float y, float z, float rx, float ry, float rz, UMaterialInterface* mat,
			bool col = false, bool sh = false)
		{ return K.Ball(x, y, z, rx, ry, rz, mat, col, sh); };

		// Front porch, canopy, columns and inviting steps.
		B(720.f, -215.f, 2.f, 320.f, 410.f, 12.f, M.Sidewalk);
		B(720.f, -430.f, -0.5f, 260.f, 46.f, 9.f, M.Sidewalk);
		B(720.f, -470.f, -1.5f, 260.f, 36.f, 7.f, M.Sidewalk);
		B(720.f, -240.f, 268.f, 360.f, 350.f, 14.f, M.Roof, false, false);
		for (float X : {555.f, 885.f})
		{
			B(X, -375.f, 134.f, 16.f, 16.f, 252.f, M.White);
		}
			B(630.f, -16.f, 186.f, 8.f, 10.f, 16.f, M.Bulb, false, false);
		B(810.f, -16.f, 186.f, 8.f, 10.f, 16.f, M.Bulb, false, false);
		AddPointLight(K.World, FVector(720.f, -40.f, 205.f), FLinearColor(1.f, 0.79f, 0.55f), 130.f, 480.f);

		// Front path, sidewalk and quiet residential road.
		B(720.f, -680.f, -1.25f, 140.f, 460.f, 1.4f, M.Sidewalk, false, false);
		B(0.f, -980.f, -1.35f, 8000.f, 130.f, 1.5f, M.Sidewalk, false, false);
		B(0.f, -1047.f, -0.7f, 8000.f, 14.f, 2.7f, M.Sidewalk, false, false);
		B(0.f, -1560.f, -1.4f, 8000.f, 850.f, 1.6f, M.Asphalt, false, false);
		B(0.f, -2044.f, -1.35f, 8000.f, 130.f, 1.5f, M.Sidewalk, false, false);
		B(0.f, -1122.f, -1.0f, 8000.f, 110.f, 1.2f, M.Grass, false, false);
		B(0.f, -1990.f, -0.4f, 8000.f, 10.f, 1.0f, M.Sidewalk, false, false);
		for (int i = -10; i <= 10; ++i)
		{
			B(i * 420.f, -1560.f, -0.45f, 170.f, 9.f, 0.9f, M.Gold, false, false);
		}

		// Two-car garage wing with a paneled door and a wide driveway.
		B(1960.f, -190.f, 135.f, 690.f, 500.f, 270.f, M.Plaster);
		B(1960.f, -190.f, 283.f, 770.f, 580.f, 22.f, M.Roof, false, false);
		B(1960.f, -442.f, 116.f, 500.f, 9.f, 212.f, M.White, false, false);
		for (int i = 0; i < 5; ++i)
		{
			B(1960.f, -447.f, 30.f + i * 40.f, 486.f, 3.f, 4.f, M.Tile, false, false);
		}
		B(1960.f, -447.f, 225.f, 130.f, 4.f, 12.f, M.Glass, false, false);
		B(1960.f, -800.f, -0.9f, 520.f, 720.f, 1.4f, M.Sidewalk, false, false);

		// Mailbox by the sidewalk.
		CY(846.f, -938.f, 46.f, 3.2f, 94.f, M.Walnut);
		B(846.f, -938.f, 102.f, 30.f, 22.f, 22.f, M.DarkMetal);
		B(846.f, -950.f, 104.f, 27.f, 1.5f, 16.f, M.Rose, false, false);

		// Flower beds on both sides of the front path.
		for (float X : {520.f, 1010.f})
		{
			B(X, -52.f, 14.f, 250.f, 62.f, 32.f, M.Terracotta, false, true);
			B(X, -52.f, 34.f, 242.f, 54.f, 26.f, M.Plant, false, true);
			for (int i = 0; i < 7; ++i)
			{
				const float FX = X - 105.f + i * 35.f;
				const float FZ = 52.f + (i % 2) * 5.f;
				BA(FX, -55.f, FZ, 6.f, 6.f, 5.f, (i % 3 == 0) ? M.Rose : ((i % 3 == 1) ? M.FruitOrange : M.Peach), false, false);
			}
		}

		// Trees in the yard and along the street.
		auto Tree = [&](float X, float Y, float S)
		{
			CY(X, Y, 145.f * S, 15.f * S, 290.f * S, M.Terracotta, false, true);
			CY(X + 15.f * S, Y + 5.f * S, 220.f * S, 7.f * S, 160.f * S, M.Walnut, false, true, FRotator(0.f, 0.f, 16.f));
			BA(X, Y, 345.f * S, 108.f * S, 100.f * S, 88.f * S, M.Plant, false, true);
			BA(X - 75.f * S, Y + 30.f * S, 305.f * S, 76.f * S, 72.f * S, 64.f * S, M.Plant, false, false);
			BA(X + 70.f * S, Y - 30.f * S, 318.f * S, 72.f * S, 68.f * S, 62.f * S, M.Plant, false, false);
		};
		Tree(-360.f, -480.f, 1.05f);
		Tree(1420.f, -640.f, 0.80f);
		Tree(-1150.f, -760.f, 0.92f);
		Tree(2750.f, -700.f, 0.95f);
		Tree(-2850.f, -300.f, 1.0f);
		Tree(4050.f, -250.f, 1.1f);
		Tree(-220.f, 1840.f, 1.20f);
		Tree(1535.f, 1720.f, 1.15f);
		Tree(880.f, 2240.f, 0.92f);

		// Street lamps.
		auto StreetLamp = [&](float X, float Y)
		{
			CY(X, Y, 7.f, 13.f, 14.f, M.DarkMetal);
			CY(X, Y, 118.f, 4.5f, 224.f, M.DarkMetal);
			B(X, Y - 18.f, 228.f, 5.f, 38.f, 5.f, M.DarkMetal, false, false);
			BA(X, Y - 35.f, 223.f, 11.f, 11.f, 7.f, M.Bulb, false, false);
		};
		StreetLamp(-900.f, -1078.f);
		StreetLamp(1080.f, -1078.f);
		StreetLamp(3050.f, -1078.f);
		StreetLamp(-2900.f, -1078.f);
		StreetLamp(-850.f, -2100.f);
		StreetLamp(1250.f, -2100.f);

		// Neighbouring houses: left and right on this side, and two across the road.
		auto FrontWindow = [&](float CX, float YFace, float ZC, float W, float H)
		{
			B(CX, YFace, ZC, W, 1.4f, H, M.Glass, false, false);
			B(CX, YFace, ZC - H * 0.5f - 4.f, W + 14.f, 3.2f, 7.f, M.White, false, false);
			B(CX, YFace, ZC + H * 0.5f + 4.f, W + 14.f, 3.2f, 7.f, M.White, false, false);
			B(CX - W * 0.5f - 4.f, YFace, ZC, 7.f, 3.2f, H + 14.f, M.White, false, false);
			B(CX + W * 0.5f + 4.f, YFace, ZC, 7.f, 3.2f, H + 14.f, M.White, false, false);
			B(CX, YFace, ZC, 3.f, 3.2f, H, M.White, false, false);
			B(CX, YFace, ZC, W, 3.2f, 3.f, M.White, false, false);
		};
		auto Neighbour = [&](float CX, float CY, float W, float D, UMaterialInterface* WallMat, bool bFrontFacingSouth)
		{
			const float H = 238.f;
			B(CX, CY, H * 0.5f, W, D, H, WallMat);
			B(CX, CY, H + 17.f, W + 80.f, D + 80.f, 20.f, M.Roof, false, false);
			const float Sign = bFrontFacingSouth ? -1.f : 1.f;
			const float FaceY = CY + (bFrontFacingSouth ? -D * 0.5f : D * 0.5f) + Sign * 1.2f;
			FrontWindow(CX - W * 0.27f, FaceY, 140.f, 190.f, 115.f);
			FrontWindow(CX + W * 0.27f, FaceY, 140.f, 190.f, 115.f);
			B(CX, FaceY, 100.f, 106.f, 8.f, 200.f, M.Walnut, false, true);
			B(CX, FaceY + Sign * 3.f, 190.f, 110.f, 3.f, 10.f, M.Gold, false, false);
			B(CX, CY - D * 0.5f - 40.f, 2.f, W * 0.55f, 80.f, 10.f, M.Sidewalk);
		};
		Neighbour(-1950.f, 210.f, 1080.f, 780.f, M.Siding, true);
		Neighbour(3450.f, 210.f, 1180.f, 800.f, M.Plaster, true);
		Neighbour(-900.f, -3060.f, 1180.f, 800.f, M.Siding, false);
		Neighbour(1380.f, -3060.f, 1080.f, 800.f, M.Plaster, false);
		// Neighbours' driveways and a few tidy hedges.
		B(-1370.f, -640.f, -0.9f, 300.f, 600.f, 1.4f, M.Sidewalk, false, false);
		B(2950.f, -650.f, -0.9f, 330.f, 600.f, 1.4f, M.Sidewalk, false, false);
		B(-1130.f, -220.f, 30.f, 190.f, 45.f, 58.f, M.Plant, false, true);
		B(2700.f, -220.f, 30.f, 190.f, 45.f, 58.f, M.Plant, false, true);

		// Back deck, pergola, outdoor dining and a barbecue.
		B(435.f, 1335.f, 5.f, 620.f, 330.f, 10.f, M.Birch);
		for (int i = 0; i < 13; ++i)
		{
			B(140.f + i * 50.f, 1335.f, 10.3f, 1.3f, 326.f, 0.5f, M.Walnut, false, false);
		}
		for (float X : {160.f, 700.f})
		{
			for (float Y : {1215.f, 1485.f})
			{
				B(X, Y, 130.f, 12.f, 12.f, 240.f, M.Walnut);
			}
		}
		B(430.f, 1215.f, 254.f, 570.f, 12.f, 14.f, M.Walnut);
		B(430.f, 1485.f, 254.f, 570.f, 12.f, 14.f, M.Walnut);
		for (int i = 0; i < 9; ++i)
		{
			B(180.f + i * 62.f, 1350.f, 261.f, 7.f, 320.f, 8.f, M.Walnut, false, false);
			if (i % 2 == 0)
			{
				BA(180.f + i * 62.f, 1250.f, 253.f, 4.5f, 4.5f, 4.5f, M.Bulb, false, false);
			}
		}
		// Patio table and four chairs (standing on the deck at z = 10).
		B(420.f, 1380.f, 46.f, 180.f, 100.f, 6.f, M.Walnut);
		for (float X : {340.f, 500.f})
		{
			for (float Y : {1340.f, 1420.f})
			{
				B(X, Y, 28.f, 6.f, 6.f, 36.f, M.Walnut);
			}
		}
		auto DeckChair = [&](float X, float Y, float BackDir)
		{
			B(X, Y, 54.f, 46.f, 46.f, 6.f, M.Walnut);
			B(X, Y + BackDir * 21.f, 82.f, 46.f, 6.f, 58.f, M.Walnut);
			B(X, Y + BackDir * 17.f, 59.5f, 38.f, 36.f, 4.f, M.Linen, false);
			for (float DX : {-17.f, 17.f})
			{
				for (float DY : {-17.f, 17.f})
				{
					CY(X + DX, Y + DY, 31.f, 2.f, 42.f, M.Walnut);
				}
			}
		};
		DeckChair(360.f, 1450.f, 1.f);
		DeckChair(480.f, 1450.f, 1.f);
		DeckChair(360.f, 1310.f, -1.f);
		DeckChair(480.f, 1310.f, -1.f);
		// Patio umbrella rising through the pergola.
		CY(420.f, 1380.f, 128.f, 2.6f, 238.f, M.DarkMetal);
		CY(420.f, 1380.f, 238.f, 112.f, 8.f, M.Linen, false, true);
		BA(420.f, 1380.f, 246.f, 5.f, 5.f, 5.f, M.Bulb);
		// Outdoor trays and a mug to throw around.
		CY(385.f, 1370.f, 83.f, 13.f, 2.f, M.Ceramic, false, false);
		CY(455.f, 1392.f, 83.f, 13.f, 2.f, M.Ceramic, false, false);
		C.Pickables->Add(CY(447.f, 1368.f, 88.f, 5.f, 11.f, M.Ceramic, false, true));

		// Barbecue grill with side shelves and wheels.
		B(720.f, 1260.f, 62.f, 74.f, 48.f, 58.f, M.DarkMetal);
		B(720.f, 1260.f, 95.f, 80.f, 56.f, 12.f, M.DarkMetal);
		B(720.f, 1260.f, 104.f, 72.f, 48.f, 8.f, M.Steel);
		B(720.f, 1260.f, 112.f, 55.f, 36.f, 6.f, M.Steel);
		B(720.f, 1280.f, 117.f, 44.f, 4.f, 4.f, M.DarkMetal, false, false);
		B(785.f, 1260.f, 91.f, 36.f, 48.f, 3.f, M.Steel, false, false);
		B(655.f, 1260.f, 91.f, 36.f, 48.f, 3.f, M.Steel, false, false);
		for (float X : {690.f, 750.f})
		{
			CY(X, 1284.f, 19.f, 13.f, 5.f, M.Plastic, false, false, FRotator(0.f, 0.f, 90.f));
		}
		CY(776.f, 1290.f, 30.f, 14.f, 42.f, M.Steel, false, true);
		C.Pickables->Add(CY(652.f, 1262.f, 97.f, 4.8f, 12.f, M.Rose, false, true));
		C.Pickables->Add(CY(785.f, 1262.f, 99.f, 4.2f, 15.f, M.Glass, false, true));

		// Flowerpots on the deck.
		for (float X : {130.f, 730.f})
		{
			CY(X, 1195.f, 26.f, 16.f, 32.f, M.Terracotta, false, true);
			CY(X, 1195.f, 54.f, 2.f, 34.f, M.Plant);
			BA(X, 1195.f, 68.f, 22.f, 20.f, 20.f, M.Plant, false, false);
			BA(X - 16.f, 1189.f, 58.f, 13.f, 13.f, 11.f, M.Plant, false, false);
			BA(X + 15.f, 1200.f, 59.f, 12.f, 12.f, 10.f, M.Plant, false, false);
		}

		// Stepping stones through the lawn to the garden shed.
		for (int i = 0; i < 7; ++i)
		{
			B(370.f + i * 20.f, 1560.f + i * 64.f, -1.1f, 84.f, 44.f, 1.3f, M.Sidewalk, false, false);
		}
		// Shed at the back of the lawn.
		B(1330.f, 2130.f, 110.f, 320.f, 280.f, 220.f, M.Siding);
		B(1330.f, 2130.f, 230.f, 370.f, 330.f, 18.f, M.Roof, false, false);
		B(1330.f, 1988.f, 98.f, 110.f, 6.f, 196.f, M.Walnut, false, true);
		B(1330.f, 1984.f, 178.f, 100.f, 4.f, 10.f, M.White, false, false);
		B(1380.f, 1991.f, 98.f, 4.f, 4.f, 16.f, M.Gold, false, false);
		BA(1220.f, 2110.f, 180.f, 32.f, 6.f, 32.f, M.Glass, false, false);

		// Timber fence enclosing the backyard.
		B(820.f, 2492.f, 104.f, 1800.f, 12.f, 212.f, M.Walnut);
		B(-54.f, 1830.f, 104.f, 12.f, 1320.f, 212.f, M.Walnut);
		B(1690.f, 1830.f, 104.f, 12.f, 1320.f, 212.f, M.Walnut);
		for (int i = 0; i < 12; ++i)
		{
			B(-55.f + i * 162.f, 2499.f, 112.f, 14.f, 18.f, 224.f, M.Birch);
		}
		for (int i = 0; i < 8; ++i)
		{
			B(-61.f, 1220.f + i * 177.f, 112.f, 18.f, 14.f, 224.f, M.Birch);
			B(1697.f, 1220.f + i * 177.f, 112.f, 18.f, 14.f, 224.f, M.Birch);
		}
		// Hedges and bright flowers along the fence.
		for (int i = 0; i < 7; ++i)
		{
			const float X = 140.f + i * 235.f;
			B(X, 2430.f, 28.f, 190.f, 60.f, 60.f, M.Plant, false, true);
			for (int j = 0; j < 4; ++j)
			{
				BA(X - 66.f + j * 44.f, 2430.f, 65.f + (j % 2) * 4.f, 7.f, 7.f, 7.f,
					(j % 2) ? M.Rose : M.Peach, false, false);
			}
		}
		for (int i = 0; i < 4; ++i)
		{
			B(-10.f, 1350.f + i * 260.f, 30.f, 50.f, 180.f, 65.f, M.Plant, false, true);
			B(1650.f, 1400.f + i * 240.f, 30.f, 50.f, 180.f, 65.f, M.Plant, false, true);
		}
		// A few garden lights for a lived-in evening feel.
		for (float X : {210.f, 650.f, 1130.f, 1540.f})
		{
			CY(X, 1540.f, 20.f, 3.f, 40.f, M.DarkMetal);
			BA(X, 1540.f, 43.f, 6.f, 6.f, 6.f, M.Bulb, false, false);
		}
		AddPointLight(K.World, FVector(420.f, 1370.f, 226.f), FLinearColor(1.f, 0.80f, 0.58f), 180.f, 650.f);
	}

	FHouseQuestSetup BuildSchoolQuestProps(FHouseBuildContext& C)
	{
		FHouseQuestSetup Q;
		FHouseKit& K = C.K;
		FHouseMats& M = C.M;
		auto B = [&](float x, float y, float z, float sx, float sy, float sz, UMaterialInterface* mat,
			bool col = true, bool sh = true, FRotator rot = FRotator::ZeroRotator)
		{ return K.Box(x, y, z, sx, sy, sz, mat, col, sh, rot); };
		auto CY = [&](float x, float y, float z, float r, float h, UMaterialInterface* mat,
			bool col = false, bool sh = false, FRotator rot = FRotator::ZeroRotator)
		{ return K.Cyl(x, y, z, r, h, mat, col, sh, rot); };
		auto Pick = [&](AStaticMeshActor* A) { if (A) { C.Pickables->Add(A); } return A; };

		// ---------------- Working refrigerator: open shell + hinged door ----------------
		// The front is open so the lit interior becomes visible when the door swings out.
		B(4.f, 495.f, 100.f, 8.f, 82.f, 200.f, M.Steel);
		B(38.f, 495.f, 198.f, 60.f, 82.f, 5.f, M.Steel);
		B(38.f, 495.f, 4.f, 60.f, 82.f, 6.f, M.Steel);
		B(38.f, 457.f, 100.f, 60.f, 5.f, 192.f, M.Steel);
		B(38.f, 533.f, 100.f, 60.f, 5.f, 192.f, M.Steel);
		B(38.f, 495.f, 80.f, 56.f, 68.f, 3.f, M.Ceramic, false, false);
		B(38.f, 495.f, 130.f, 56.f, 68.f, 3.f, M.Ceramic, false, false);
		// A few groceries make the interior feel lived-in; only the butter is required.
		B(28.f, 490.f, 94.f, 15.f, 13.f, 25.f, M.Linen, false, false);
		B(28.f, 490.f, 107.f, 15.5f, 13.5f, 3.f, M.BookBlue, false, false);
		CY(52.f, 508.f, 93.f, 5.f, 20.f, M.Rose, false, false);
		CY(50.f, 478.f, 91.f, 3.2f, 16.f, M.Glass, false, false);
		B(25.f, 510.f, 90.f, 12.f, 12.f, 16.f, M.FruitGreen, false, false);
		B(55.f, 480.f, 138.f, 14.f, 12.f, 9.f, M.Peach, false, false);
		// Butter sits on the upper shelf, visible only with the door open.
		UMaterialInterface* ButterMat = M.Butter ? M.Butter : M.Peach;
		Q.Butter = Pick(B(40.f, 490.f, 135.2f, 16.f, 9.f, 7.5f, ButterMat, false, true,
			FRotator(0.f, 7.f, 0.f)));
		if (Q.Butter) { Q.Butter->SetActorHiddenInGame(true); }
		Q.FridgeDoor = B(HouseFridgeClosedCenter.X, HouseFridgeClosedCenter.Y, HouseFridgeClosedCenter.Z,
			4.f, 72.f, 192.f, M.Steel, true, true);
		Q.FridgeHandle = B(73.5f, 521.f, 128.f, 2.5f, 3.f, 44.f, M.DarkMetal, false, false);

		// ---------------- Backpack next to the bed ----------------
		Q.Backpack = B(HouseBackpackCenter.X, HouseBackpackCenter.Y, HouseBackpackCenter.Z,
			34.f, 24.f, 42.f, M.Denim, false, true);
		B(260.f, 164.f, 44.5f, 36.f, 26.f, 4.5f, M.Leather, false, true);
		B(278.f, 165.f, 20.f, 4.f, 20.f, 20.f, M.Leather, false, true);
		B(281.f, 165.f, 30.f, 1.2f, 14.f, 1.2f, M.Gold, false, false);
		for (float X : {256.f, 264.f})
		{
			B(X, 152.f, 25.f, 2.5f, 1.5f, 34.f, M.Leather, false, false);
		}

		// ---------------- Three required textbooks, on the desk ----------------
		auto Textbook = [&](float x, float y, UMaterialInterface* mat, float yaw) -> AStaticMeshActor*
		{
			AStaticMeshActor* Book = B(x, y, 78.3f, 30.f, 22.f, 4.6f, mat, false, true, FRotator(0.f, yaw, 0.f));
			if (Book) { C.Pickables->Add(Book); }
			return Book;
		};
		// Left of the monitor: two books side by side; one on the right for easy spotting.
		Q.Textbooks.Add(Textbook(282.f, 58.f, M.BookBlue, 7.f));
		Q.Textbooks.Add(Textbook(283.f, 82.f, M.BookRed, -4.f));
		Q.Textbooks.Add(Textbook(427.f, 58.f, M.Leather, 4.f));

		// ---------------- Breakfast items around the kitchen ----------------
		// Cutting board: on the west worktop above the drawers.
		Q.Board = Pick(B(36.f, 885.f, 99.3f, 42.f, 27.f, 2.6f, M.Birch, false, true,
			FRotator(0.f, 3.f, 0.f)));
		// Bread loaf on the back counter, next to the sink.
		Q.Bread = Pick(K.Ball(262.f, 1102.f, 106.5f, 16.f, 10.5f, 8.5f, M.Bread, false, true));
		// Kitchen knife on the right-hand counter, near the stove.
		UStaticMesh* KnifeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NWS/Characters/Sarmat/SM_KitchenKnife.SM_KitchenKnife"));
		if (KnifeMesh)
		{
			Q.Knife = K.Make(KnifeMesh, nullptr, FVector(730.f, 1092.f, 99.8f), FVector(1.f, 1.f, 1.f),
				FRotator(0.f, 25.f, 90.f), false, true);
			if (Q.Knife) { C.Pickables->Add(Q.Knife); }
		}

		// ---------------- Preparation place on the island ----------------
		// A thin sage cutting mat marks the spot where every ingredient belongs.
		B(338.f, 780.f, 99.5f, 96.f, 56.f, 0.8f, M.Sage, false, false);
		// Sandwich (appears only after the hold-F preparation is complete).
		Q.Sandwich = Pick(K.Ball(338.f, 782.f, HousePrepSurfaceZ + 8.4f, 13.f, 18.f, 8.f, M.Bread, false, true));
		if (Q.Sandwich) { Q.Sandwich->SetActorHiddenInGame(true); }

		// ---------------- Closed front door (opened only after breakfast) ----------------
		Q.FrontDoor = B(HouseFrontDoorClosedCenter.X, HouseFrontDoorClosedCenter.Y, HouseFrontDoorClosedCenter.Z,
			136.f, 8.f, 228.f, M.Walnut, true, true);
		return Q;
	}
}

void ANWSStoryPlayerController::BuildHouseWorld()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	HousePickables.Reset();
	MirrorPlanes.Reset();
	MirrorCenters.Reset();
	MirrorNormals.Reset();
	MirrorCaptureActors.Reset();
	MirrorTargets.Reset();
	MirrorMaterials.Reset();

	FHouseBuildContext C;
	C.K.World = World;
	C.K.Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	C.K.Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	C.K.Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	C.Pickables = &HousePickables;
	C.MirrorPlanes = &MirrorPlanes;
	C.MirrorCenters = &MirrorCenters;
	C.MirrorNormals = &MirrorNormals;
	if (!C.K.Cube || !C.K.Cylinder || !C.K.Sphere)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS HOUSE: basic shape meshes are missing."));
		return;
	}
	C.M.White = LoadStoryMat(TEXT("M_StoryWhite"));
	C.M.Cloud = LoadStoryMat(TEXT("M_StoryCloud"));
	C.M.Mist = LoadStoryMat(TEXT("M_StoryMist"));
	C.M.Plaster = LoadStoryMat(TEXT("M_StoryPlaster"));
	C.M.Sage = LoadStoryMat(TEXT("M_StoryPlasterSage"));
	C.M.Oak = LoadStoryMat(TEXT("M_StoryOak"));
	C.M.Walnut = LoadStoryMat(TEXT("M_StoryWalnut"));
	C.M.Birch = LoadStoryMat(TEXT("M_StoryBirch"));
	C.M.Tile = LoadStoryMat(TEXT("M_StoryTile"));
	C.M.Carpet = LoadStoryMat(TEXT("M_StoryCarpetBeige"));
	C.M.Linen = LoadStoryMat(TEXT("M_StoryLinen"));
	C.M.Denim = LoadStoryMat(TEXT("M_StoryDenim"));
	C.M.Sofa = LoadStoryMat(TEXT("M_StorySofa"));
	C.M.Rose = LoadStoryMat(TEXT("M_StoryRose"));
	C.M.Steel = LoadStoryMat(TEXT("M_StorySteel"));
	C.M.DarkMetal = LoadStoryMat(TEXT("M_StoryDarkMetal"));
	C.M.Plastic = LoadStoryMat(TEXT("M_StoryPlastic"));
	C.M.Glass = LoadStoryMat(TEXT("M_StoryGlassWindow"));
	C.M.Grass = LoadStoryMat(TEXT("M_StoryGrass"));
	C.M.Asphalt = LoadStoryMat(TEXT("M_StoryAsphaltV2"));
	C.M.Sidewalk = LoadStoryMat(TEXT("M_StorySidewalk"));
	C.M.Siding = LoadStoryMat(TEXT("M_StorySiding"));
	C.M.Roof = LoadStoryMat(TEXT("M_StoryRoof"));
	C.M.Gold = LoadStoryMat(TEXT("M_StoryGold"));
	C.M.Leather = LoadStoryMat(TEXT("M_StoryLeather"));
	C.M.Rug = LoadStoryMat(TEXT("M_StoryRug"));
	C.M.Plant = LoadStoryMat(TEXT("M_StoryPlant"));
	C.M.Ceramic = LoadStoryMat(TEXT("M_StoryCeramic"));
	C.M.Peach = LoadStoryMat(TEXT("M_StoryPeach"));
	C.M.Bulb = LoadStoryMat(TEXT("M_StoryWarmBulb"));
	C.M.Water = LoadStoryMat(TEXT("M_StoryWater"));
	C.M.Terracotta = LoadStoryMat(TEXT("M_StoryTerracotta"));
	C.M.BookRed = LoadStoryMat(TEXT("M_StoryBookRed"));
	C.M.BookBlue = LoadStoryMat(TEXT("M_StoryBookBlue"));
	C.M.FruitOrange = LoadStoryMat(TEXT("M_StoryFruitOrange"));
	C.M.FruitGreen = LoadStoryMat(TEXT("M_StoryFruitGreen"));
	C.M.Bread = LoadStoryMat(TEXT("M_StoryBread"));
	C.M.Screen = LoadStoryMat(TEXT("M_StoryScreen"));
	C.M.Butter = LoadStoryMat(TEXT("M_StoryButter"));
	C.M.MirrorBase = LoadStoryMat(TEXT("M_StoryMirror"));

	if (!C.M.Plaster || !C.M.Oak || !C.M.Walnut)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS HOUSE: palette materials are missing."));
		return;
	}
	BuildNeighborhoodSky(C.K);
	BuildHouseShell(C);
	FurnishSarmatRoom(C);
	FurnishHall(C);
	FurnishParentsRoom(C);
	FurnishBathroom(C);
	FurnishToilet(C);
	FurnishKitchen(C);
	FurnishLivingDining(C);
	BuildExteriorAndBackyard(C);
	FHouseQuestSetup Quest = BuildSchoolQuestProps(C);
	TextbookActors.Reset();
	for (AStaticMeshActor* Book : Quest.Textbooks) { if (Book) { TextbookActors.Add(Book); } }
	BackpackActor = Quest.Backpack;
	BoardActor = Quest.Board;
	QuestKnifeActor = Quest.Knife;
	BreadActor = Quest.Bread;
	ButterActor = Quest.Butter;
	SandwichActor = Quest.Sandwich;
	FridgeDoorActor = Quest.FridgeDoor;
	FridgeHandleActor = Quest.FridgeHandle;
	FrontDoorActor = Quest.FrontDoor;

	HousePickables.RemoveAll([](const TObjectPtr<AActor>& A) { return A == nullptr; });
	SetupHouseMirrors();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: house and neighbourhood built. Pickables=%d Mirrors=%d"),
		HousePickables.Num(), MirrorPlanes.Num());
}

void ANWSStoryPlayerController::BeginHouseScene()
{
	bHouseMode = true;
	HouseTime = 0.f;
	bHouseWakeFinished = false;
	bHousePantStarted = false;
	bHouseThemeStarted = false;
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
	AimedHouseIndex = INDEX_NONE;
	AimedHouseInteract = EHouseInteractKind::None;
	HeldHouseObject = nullptr;
	HeldQuestItem = EHouseQuestItem::None;
	QuestStage = 0;
	bBook1Placed = bBook2Placed = bBook3Placed = false;
	bBoardPlaced = bKnifePlaced = bBreadPlaced = bButterPlaced = false;
	bSandwichMade = bSandwichEaten = false;
	bKnifeVisionActive = false;
	bKnifeVisionSeen = false;
	KnifeVisionTime = 0.f;
	KnifeVisionEndTime = -1.f;
	HouseVisionDarkness = 0.f;
	bFridgeOpen = false;
	FridgeOpenAlpha = 0.f;
	bFrontDoorOpen = false;
	FrontDoorOpenAlpha = 0.f;
	SandwichCraftProgress = 0.f;
	bHouseEndingShown = false;
	HouseEndingStartedAt = 0.f;
	DreamSkipHold = 0.f;
	HouseThemeStartHouseTime = 0.f;
	HouseThemeDistortedAudio = nullptr;
	SchoolPianoAudio = nullptr;
	bHouseOutroActive = false;
	HouseOutroStartTime = 0.f;
	bHouseCutsceneActive = false;
	HouseCutsceneElapsed = 0.f;
	HouseCutsceneSkipHold = 0.f;
	HouseCutsceneLoggedShot = -1;
	bHouseCheatAllDone = false;
	HouseCheatBuffer.Reset();
	bShowMouseCursor = false;
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bDevAutoHouse = FParse::Param(FCommandLine::Get(), TEXT("NWSDevHouseAuto"));
	bDevHouseTour = FParse::Param(FCommandLine::Get(), TEXT("NWSDevHouseTour"));
	bDevHouseOutro = FParse::Param(FCommandLine::Get(), TEXT("NWSDevHouseOutro"));
	DevHouseStop = 0;
	DevHouseStopTime = 0.f;
	HouseLogAccum = 0.f;
	SchoolCutsceneTextures.Reset();
	for (int32 i = 0; i < SchoolCutsceneShotCount; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/NWS/Story/Cutscene/T_SchoolCutscene%02d.T_SchoolCutscene%02d"), i, i);
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
		if (Texture) { SchoolCutsceneTextures.Add(Texture); }
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: school cutscene textures loaded: %d / %d"), SchoolCutsceneTextures.Num(), SchoolCutsceneShotCount);
	BuildHouseWorld();
	SpawnHousePawn();
	CreateStoryHud();
	ApplyStorySettings();
	if (StoryPawn) { StoryPawn->SetMirrorBodyVisible(false); }
	UpdateHouseWakeCamera(0.f);
	UpdateHouseHudSnapshot();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: house waking sequence ready."));
}

void ANWSStoryPlayerController::SpawnHousePawn()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	StoryPawn = World->SpawnActor<ANWSStoryPawn>(ANWSStoryPawn::StaticClass(),
		FVector(320.f, 250.f, 92.f), FRotator::ZeroRotator, P);
	if (!StoryPawn)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS HOUSE: could not spawn the first-person pawn."));
		return;
	}
	StoryPawn->ConfigureForHouse();
	Possess(StoryPawn);
	StoryPawn->SetActorLocation(FVector(320.f, 250.f, 92.f));
	SetControlRotation(FRotator::ZeroRotator);
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_None);
		Movement->MaxWalkSpeed = HouseWalkSpeed;
	}
}

void ANWSStoryPlayerController::UpdateHouseWakeCamera(float Time)
{
	if (!StoryPawn) { return; }
	FVector Loc;
	FRotator Rot;
	if (Time < 1.05f)
	{
		// Lying on his back in the bed, looking at the ceiling and breathing slowly.
		const float B = FMath::Sin(Time * 2.1f);
		Loc = FVector(-170.f, 0.f, -32.f + 0.4f * B);
		Rot = FRotator(82.f + 0.35f * B, -6.f, -1.5f);
	}
	else if (Time < 1.42f)
	{
		// Sudden jolt upright.
		const float U = (Time - 1.05f) / 0.37f;
		const float E = 1.f - (1.f - U) * (1.f - U);
		Loc = FVector(FMath::Lerp(-170.f, -150.f, E), 0.f, FMath::Lerp(-32.f, 22.f, E));
		Rot.Pitch = FMath::Lerp(82.f, 12.f, E);
		Rot.Yaw = FMath::Lerp(-6.f, -4.f, E);
		Rot.Roll = FMath::Lerp(-1.5f, 0.f, E);
	}
	else if (Time < 4.05f)
	{
		// Sitting on the edge of the bed, catching his breath.
		const float PT = Time - 1.42f;
		const float Decay = FMath::Exp(-PT * 0.32f);
		const float Breath = FMath::Sin(PT * 9.2f);
		Loc = FVector(-150.f, 0.f, 22.f + 0.9f * Breath * Decay);
		Rot = FRotator(12.f + 1.3f * Breath * Decay, -4.f, 0.f);
	}
	else if (Time < 7.95f)
	{
		// Catching his breath is over: he sits for a while and slowly looks around
		// the room — towards the door, then the window, and back again.
		auto Ease = [](float U) { U = FMath::Clamp(U, 0.f, 1.f); return U * U * (3.f - 2.f * U); };
		float Yaw = -4.f;
		float Pitch = 12.f;
		if (Time < 4.35f)
		{
			Pitch = FMath::Lerp(12.f, 7.f, Ease((Time - 4.05f) / 0.30f));
		}
		else if (Time < 5.25f)
		{
			Yaw = FMath::Lerp(-4.f, 32.f, Ease((Time - 4.35f) / 0.90f));
			Pitch = 7.f;
		}
		else if (Time < 5.65f)
		{
			Yaw = 32.f;
			Pitch = 7.f;
		}
		else if (Time < 6.75f)
		{
			Yaw = FMath::Lerp(32.f, -52.f, Ease((Time - 5.65f) / 1.10f));
			Pitch = FMath::Lerp(7.f, 4.f, Ease((Time - 5.65f) / 1.10f));
		}
		else if (Time < 7.20f)
		{
			Yaw = -52.f;
			Pitch = 4.f;
		}
		else
		{
			const float E = Ease((Time - 7.20f) / 0.75f);
			Yaw = FMath::Lerp(-52.f, -5.f, E);
			Pitch = FMath::Lerp(4.f, 0.f, E);
		}
		Loc = FVector(-150.f, 0.f, 22.f + 0.25f * FMath::Sin((Time - 4.05f) * 1.75f));
		Rot = FRotator(Pitch, Yaw, 0.f);
	}
	else
	{
		// Slowly gets up from the bed, leaning forward first and rising gradually.
		const float U = FMath::Clamp((Time - 7.95f) / (HouseWakeDuration - 7.95f), 0.f, 1.f);
		const float E = U * U * (3.f - 2.f * U);
		Loc = FVector(FMath::Lerp(-150.f, 0.f, E), 0.f, FMath::Lerp(22.f, 64.f, E));
		Rot = FRotator(0.f, FMath::Lerp(-5.f, 0.f, E), 0.f);
	}
	StoryPawn->SetWakeView(true, Loc, Rot);
}

EHouseQuestItem ANWSStoryPlayerController::GetHouseQuestKind(AActor* Actor) const
{
	if (!Actor) { return EHouseQuestItem::None; }
	for (int32 i = 0; i < TextbookActors.Num() && i < 3; ++i)
	{
		if (TextbookActors[i] == Actor) { return static_cast<EHouseQuestItem>(static_cast<uint8>(EHouseQuestItem::Algebra) + i); }
	}
	if (Actor == BoardActor) { return EHouseQuestItem::Board; }
	if (Actor == QuestKnifeActor) { return EHouseQuestItem::Knife; }
	if (Actor == BreadActor) { return EHouseQuestItem::Bread; }
	if (Actor == ButterActor) { return EHouseQuestItem::Butter; }
	if (Actor == SandwichActor) { return EHouseQuestItem::Sandwich; }
	return EHouseQuestItem::None;
}

bool ANWSStoryPlayerController::IsIngredientPlaced(EHouseQuestItem Kind) const
{
	switch (Kind)
	{
	case EHouseQuestItem::Board: return bBoardPlaced;
	case EHouseQuestItem::Knife: return bKnifePlaced;
	case EHouseQuestItem::Bread: return bBreadPlaced;
	case EHouseQuestItem::Butter: return bButterPlaced;
	default: return false;
	}
}

void ANWSStoryPlayerController::UpdateHouseHudSnapshot()
{
	FStoryHudSnapshot Next;
	Next.bHouseMode = true;
	const float FadeT = FMath::Clamp(HouseTime / HouseWakeFadeTime, 0.f, 1.f);
	Next.FadeAlpha = bHouseWakeFinished ? 0.f : 1.f - FadeT * FadeT * (3.f - 2.f * FadeT);

	if (bHouseOutroActive)
	{
		Next.CrosshairAlpha = 0.f;
		Next.FadeAlpha = 0.f;
		Next.bCarryingItem = false;
		Next.bChargingThrow = false;
		Next.ThrowCharge = 0.f;
		AimedHouseIndex = INDEX_NONE;
		AimedHouseInteract = EHouseInteractKind::None;
		if (bHouseCutsceneActive)
		{
			int32 Shot = 0;
			float Local = HouseCutsceneElapsed;
			while (Shot < SchoolCutsceneShotCount - 1 && Local >= SchoolCutsceneShots[Shot].Duration)
			{
				Local -= SchoolCutsceneShots[Shot].Duration;
				++Shot;
			}
			Next.bCutscene = true;
			Next.CutsceneElapsed = HouseCutsceneElapsed;
			Next.CutsceneShotIndex = Shot;
			Next.CutsceneShotTime = Local;
			Next.CutsceneShotDuration = SchoolCutsceneShots[Shot].Duration;
			Next.CutsceneCaption = FString();
			Next.CutsceneCaptionAlpha = 1.f;
			for (const FSchoolCutsceneCaptionCue& Cue : SchoolCutsceneCaptions)
			{
				if (HouseCutsceneElapsed >= Cue.Start && HouseCutsceneElapsed < Cue.End)
				{
					Next.CutsceneCaption = FString(Cue.Text);
					const float Fade = 0.15f;
					const float Into = FMath::Clamp((HouseCutsceneElapsed - Cue.Start) / Fade, 0.f, 1.f);
					const float Out = FMath::Clamp((Cue.End - HouseCutsceneElapsed) / Fade, 0.f, 1.f);
					Next.CutsceneCaptionAlpha = FMath::Min(Into, Out);
					break;
				}
			}
			Next.CutsceneTexture = SchoolCutsceneTextures.IsValidIndex(Shot) ? SchoolCutsceneTextures[Shot].Get() : nullptr;
			Next.bShowHoldProgress = true;
			Next.HoldProgress = FMath::Clamp(HouseCutsceneSkipHold / 1.0f, 0.f, 1.f);
			Next.HoldLabel = FString(TEXT("УДЕРЖИВАЙТЕ X — ПРОПУСТИТЬ КАТ-СЦЕНУ"));
		}
		else
		{
			const float OutT = FMath::Clamp((HouseTime - HouseOutroStartTime) / HouseOutroFadeDuration, 0.f, 1.f);
			Next.FadeAlpha = FMath::Pow(OutT, 1.25f);
		}
		HudSnapshot = Next;
		return;
	}
	if (bHouseEndingShown)
	{
		Next.bEnding = true;
		Next.EndingAlpha = FMath::Clamp((HouseTime - HouseEndingStartedAt) / 0.95f, 0.f, 1.f);
		Next.CrosshairAlpha = 0.f;
		Next.FadeAlpha = 0.f;
		AimedHouseIndex = INDEX_NONE;
		AimedHouseInteract = EHouseInteractKind::None;
		HudSnapshot = Next;
		return;
	}

	const bool bVisionDim = bKnifeVisionActive || HouseVisionDarkness > 0.001f;
	Next.CrosshairAlpha = (bHouseWakeFinished && !bVisionDim) ? 1.f : 0.f;
	if (bHouseWakeFinished)
	{
		Next.FadeAlpha = FMath::Max(Next.FadeAlpha, HouseVisionDarkness);
	}
	Next.bCarryingItem = HeldHouseObject != nullptr;
	Next.bChargingThrow = bHouseChargingThrow;
	Next.ThrowCharge = HouseThrowCharge;
	AimedHouseIndex = INDEX_NONE;
	AimedHouseInteract = EHouseInteractKind::None;

	const int32 BooksDone = (bBook1Placed ? 1 : 0) + (bBook2Placed ? 1 : 0) + (bBook3Placed ? 1 : 0);
	const int32 ItemsDone = (bBoardPlaced ? 1 : 0) + (bKnifePlaced ? 1 : 0)
		+ (bBreadPlaced ? 1 : 0) + (bButterPlaced ? 1 : 0);

	if (bHouseWakeFinished)
	{
		Next.ObjectiveAlpha = FMath::Clamp((HouseTime - HouseWakeDuration) / 0.70f, 0.f, 1.f);
		Next.ObjectiveMain = FString(TEXT("СОБРАТЬСЯ В ШКОЛУ"));
		Next.ObjectiveItems.Add(FString(TEXT("собрать портфель")));
		Next.ObjectiveItems.Add(FString(TEXT("поесть")));
		Next.ObjectiveItems.Add(FString(TEXT("выйти на улицу")));
		Next.ObjectiveCurrent = bHouseCheatAllDone ? 3 : QuestStage;
		if (QuestStage == 0)
		{
			if (HeldQuestItem == EHouseQuestItem::Algebra || HeldQuestItem == EHouseQuestItem::Literature
				|| HeldQuestItem == EHouseQuestItem::History)
			{
				Next.ObjectiveDetail = FString(TEXT("Положи учебник в портфель возле кровати"));
			}
			else
			{
				Next.ObjectiveDetail = FString::Printf(TEXT("Учебники — на столе. Портфель — возле кровати. Собрано: %d / 3"), BooksDone);
			}
		}
		else if (QuestStage == 1)
		{
			if (HeldQuestItem == EHouseQuestItem::Sandwich)
			{
				Next.ObjectiveDetail = FString(TEXT("ЛКМ — съесть бутерброд"));
			}
			else if (bSandwichMade)
			{
				Next.ObjectiveDetail = FString(TEXT("Возьми бутерброд со стола"));
			}
			else if (HeldQuestItem == EHouseQuestItem::Knife && !HeldHouseObject && bKnifeVisionSeen)
			{
				Next.ObjectiveDetail = FString(TEXT("Отнеси нож к столу"));
			}
			else if (ItemsDone >= 4)
			{
				Next.ObjectiveDetail = FString(TEXT("Зажми F у стола — приготовь бутерброд"));
			}
			else
			{
				Next.ObjectiveDetail = FString::Printf(TEXT("На столе: %d / 4  ·  доска, нож, хлеб, масло"), ItemsDone);
			}
		}
		else if (QuestStage == 2)
		{
			Next.ObjectiveDetail = bHouseCheatAllDone
				? FString(TEXT("Все задания выполнены. Выход открыт."))
				: bFrontDoorOpen
				? FString(TEXT("Выйди из дома"))
				: FString(TEXT("Открой входную дверь и выйди из дома"));
		}
	}

	if (bHouseWakeFinished && !bKnifeVisionActive && StoryPawn)
	{
		FVector CamLoc;
		FRotator CamRot;
		GetPlayerViewPoint(CamLoc, CamRot);
		const FVector Forward = CamRot.Vector();

		auto ProjectHudBox = [&](const FBox& Box)
		{
			const FVector Extent = Box.GetExtent();
			const FVector BoxCenter = Box.GetCenter();
			int32 VX = 0, VY = 0;
			GetViewportSize(VX, VY);
			if (VX <= 0 || VY <= 0) { return; }
			FVector2D Min(1e9, 1e9), Max(-1e9, -1e9);
			bool bAny = false;
			for (int32 i = 0; i < 8; ++i)
			{
				const FVector P = BoxCenter + Extent * FVector((i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f);
				FVector2D Screen;
				if (ProjectWorldLocationToScreen(P, Screen, true))
				{
					Min = FVector2D::Min(Min, Screen);
					Max = FVector2D::Max(Max, Screen);
					bAny = true;
				}
			}
			FVector2D KeyScreen;
			if (ProjectWorldLocationToScreen(BoxCenter, KeyScreen, true))
			{
				Next.KeyPos = FVector2D(KeyScreen.X / VX, KeyScreen.Y / VY);
			}
			else if (bAny)
			{
				Next.KeyPos = FVector2D((Min.X + Max.X) / (2.f * VX), (Min.Y + Max.Y) / (2.f * VY));
			}
			if (bAny)
			{
				Next.bHasTarget = true;
				Next.TargetBox = FBox2D(FVector2D(Min.X / VX, Min.Y / VY), FVector2D(Max.X / VX, Max.Y / VY));
			}
		};
		auto HitBox = [&](const FVector& Center, const FVector& Extent, float MaxDist, float MinDot) -> bool
		{
			const FVector To = Center - CamLoc;
			const float Dist = To.Size();
			if (Dist < 1.f || Dist > MaxDist) { return false; }
			return FVector::DotProduct(Forward, To / Dist) >= MinDot;
		};
		auto TryActorBox = [&](AActor* A, float MaxDist, float MinDot) -> bool
		{
			if (!A) { return false; }
			const FBox Box = A->GetComponentsBoundingBox(true);
			if (!HitBox(Box.GetCenter(), Box.GetExtent(), MaxDist, MinDot)) { return false; }
			ProjectHudBox(Box);
			return true;
		};
		auto TryFixedBox = [&](const FVector& Center, const FVector& Extent, float MaxDist, float MinDot) -> bool
		{
			if (!HitBox(Center, Extent, MaxDist, MinDot)) { return false; }
			ProjectHudBox(FBox(Center - Extent, Center + Extent));
			return true;
		};

		const bool bHeldBook = HeldQuestItem == EHouseQuestItem::Algebra || HeldQuestItem == EHouseQuestItem::Literature
			|| HeldQuestItem == EHouseQuestItem::History;
		const bool bHeldIngredient = HeldQuestItem == EHouseQuestItem::Board || HeldQuestItem == EHouseQuestItem::Knife
			|| HeldQuestItem == EHouseQuestItem::Bread || HeldQuestItem == EHouseQuestItem::Butter;

		if (bHeldBook)
		{
			if (TryActorBox(BackpackActor, 330.f, 0.90f))
			{
				AimedHouseInteract = EHouseInteractKind::Backpack;
				Next.TargetVerb = FString(TEXT("ПОЛОЖИТЬ УЧЕБНИК В ПОРТФЕЛЬ"));
			}
		}
		else if (bHeldIngredient)
		{
			if (TryFixedBox(HousePrepCenter, HousePrepExtent, 330.f, 0.88f))
			{
				AimedHouseInteract = EHouseInteractKind::PrepStation;
				Next.TargetVerb = FString(TEXT("ПОЛОЖИТЬ НА СТОЛ"));
			}
		}
		else if (HeldQuestItem == EHouseQuestItem::Sandwich)
		{
			// LMB is handled in TickHouse; the objective detail shows the prompt.
		}
		else if (!HeldHouseObject)
		{
			float BestDot = 0.f;
			int32 Best = INDEX_NONE;
			for (int32 i = 0; i < HousePickables.Num(); ++i)
			{
				AActor* A = HousePickables[i];
				if (!A || A->IsHidden()) { continue; }
				const EHouseQuestItem Kind = GetHouseQuestKind(A);
				bool bAllow = true;
				if (Kind == EHouseQuestItem::Algebra || Kind == EHouseQuestItem::Literature || Kind == EHouseQuestItem::History)
				{
					const bool bDone = Kind == EHouseQuestItem::Algebra ? bBook1Placed
						: (Kind == EHouseQuestItem::Literature ? bBook2Placed : bBook3Placed);
					bAllow = QuestStage == 0 && !bDone;
				}
				else if (Kind == EHouseQuestItem::Board || Kind == EHouseQuestItem::Knife
					|| Kind == EHouseQuestItem::Bread || Kind == EHouseQuestItem::Butter)
				{
					bAllow = QuestStage == 1 && !IsIngredientPlaced(Kind);
					if (Kind == EHouseQuestItem::Butter && !bFridgeOpen) { bAllow = false; }
				}
				else if (Kind == EHouseQuestItem::Sandwich)
				{
					bAllow = QuestStage == 1 && bSandwichMade && !bSandwichEaten;
				}
				if (!bAllow) { continue; }
				UStaticMeshComponent* C = Cast<UStaticMeshComponent>(A->GetComponentByClass(UStaticMeshComponent::StaticClass()));
				if (!C) { continue; }
				if (C->IsSimulatingPhysics() && C->GetPhysicsLinearVelocity().Size() > 80.f) { continue; }
				const FBox Box = A->GetComponentsBoundingBox(true);
				const FVector Center = Box.GetCenter();
				const FVector To = Center - CamLoc;
				const float Dist = To.Size();
				if (Dist > HousePickupDistance || Dist < 1.f) { continue; }
				const float Dot = FVector::DotProduct(Forward, To / Dist);
				if (Dot > 0.958f && Dot > BestDot)
				{
					BestDot = Dot;
					Best = i;
				}
			}
			if (Best != INDEX_NONE)
			{
				AActor* A = HousePickables[Best];
				AimedHouseIndex = Best;
				AimedHouseInteract = EHouseInteractKind::Pickable;
				switch (GetHouseQuestKind(A))
				{
				case EHouseQuestItem::Algebra:
				case EHouseQuestItem::Literature:
				case EHouseQuestItem::History: Next.TargetVerb = FString(TEXT("ВЗЯТЬ УЧЕБНИК")); break;
				case EHouseQuestItem::Board: Next.TargetVerb = FString(TEXT("ВЗЯТЬ РАЗДЕЛОЧНУЮ ДОСКУ")); break;
				case EHouseQuestItem::Knife: Next.TargetVerb = FString(TEXT("ВЗЯТЬ НОЖ")); break;
				case EHouseQuestItem::Bread: Next.TargetVerb = FString(TEXT("ВЗЯТЬ ХЛЕБ")); break;
				case EHouseQuestItem::Butter: Next.TargetVerb = FString(TEXT("ВЗЯТЬ МАСЛО")); break;
				case EHouseQuestItem::Sandwich: Next.TargetVerb = FString(TEXT("ВЗЯТЬ БУТЕРБРОД")); break;
				default: Next.TargetVerb = FString(TEXT("ПОДНЯТЬ")); break;
				}
				ProjectHudBox(A->GetComponentsBoundingBox(true));
			}
			else if (QuestStage == 1)
			{
				if (!bSandwichMade && ItemsDone >= 4
					&& TryFixedBox(HousePrepCenter, HousePrepExtent, 330.f, 0.88f))
				{
					AimedHouseInteract = EHouseInteractKind::PrepStation;
					Next.TargetVerb = FString(TEXT("ЗАЖМИ F — ГОТОВИТЬ БУТЕРБРОД"));
				}
				else if (TryFixedBox(FVector(70.f, 495.f, 108.f), FVector(30.f, 46.f, 106.f), 300.f, 0.90f))
				{
					AimedHouseInteract = EHouseInteractKind::Fridge;
					Next.TargetVerb = bFridgeOpen
						? FString(TEXT("ЗАКРЫТЬ ХОЛОДИЛЬНИК"))
						: FString(TEXT("ОТКРЫТЬ ХОЛОДИЛЬНИК"));
				}
			}
			if (AimedHouseInteract == EHouseInteractKind::None && QuestStage == 2 && !bFrontDoorOpen && FrontDoorActor)
			{
				if (TryActorBox(FrontDoorActor, 330.f, 0.90f))
				{
					AimedHouseInteract = EHouseInteractKind::FrontDoor;
					Next.TargetVerb = FString(TEXT("ОТКРЫТЬ ВХОДНУЮ ДВЕРЬ"));
				}
			}
		}

		if (AimedHouseInteract == EHouseInteractKind::PrepStation && HeldQuestItem == EHouseQuestItem::None
			&& QuestStage == 1 && ItemsDone >= 4 && !bSandwichMade)
		{
			Next.bShowHoldProgress = true;
			Next.HoldProgress = FMath::Clamp(SandwichCraftProgress, 0.f, 1.f);
			Next.HoldLabel = FString(TEXT("ГОТОВИМ БУТЕРБРОД"));
		}
	}
	HudSnapshot = Next;
}

void ANWSStoryPlayerController::PickUpHouseObject(AActor* Actor)
{
	if (!Actor || HeldHouseObject) { return; }
	UStaticMeshComponent* C = Cast<UStaticMeshComponent>(Actor->GetComponentByClass(UStaticMeshComponent::StaticClass()));
	if (!C) { return; }
	C->SetSimulatePhysics(false);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldHouseObject = Actor;
	const EHouseQuestItem Kind = GetHouseQuestKind(Actor);
	HeldQuestItem = Kind;
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
	AimedHouseIndex = INDEX_NONE;
	AimedHouseInteract = EHouseInteractKind::None;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: picked up house object %s"), *Actor->GetName());
	if (Kind == EHouseQuestItem::Knife && !bKnifeVisionSeen)
	{
		bKnifeVisionSeen = true;
		bKnifeVisionActive = true;
		KnifeVisionTime = 0.f;
		KnifeVisionEndTime = -1.f;
		HouseVisionDarkness = 0.f;
		if (StoryPawn)
		{
			if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
			}
		}
		if (HouseThemeDistortedSound)
		{
			const float Position = FMath::Fmod(FMath::Max(0.f, HouseTime - HouseThemeStartHouseTime), 120.f);
			HouseThemeDistortedAudio = UGameplayStatics::SpawnSound2D(this, HouseThemeDistortedSound, 0.05f,
				1.f, Position, nullptr, false, false);
			UE_LOG(LogNWS, Log, TEXT("NWS AUDIO: distortion layer started at %.2fs (playing=%d)."), Position,
				HouseThemeDistortedAudio && HouseThemeDistortedAudio->IsPlaying() ? 1 : 0);
		}
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: knife gaze vision started."));
	}
}

void ANWSStoryPlayerController::ThrowHeldHouseObject()
{
	if (!HeldHouseObject || HeldQuestItem != EHouseQuestItem::None) { return; }
	AActor* A = HeldHouseObject;
	UStaticMeshComponent* C = Cast<UStaticMeshComponent>(A->GetComponentByClass(UStaticMeshComponent::StaticClass()));
	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Fwd = CamRot.Vector();
	const FVector Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
	const float Speed = FMath::Lerp(520.f, 1450.f, HouseThrowCharge);
	if (C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetSimulatePhysics(true);
		C->SetEnableGravity(true);
		C->SetPhysicsLinearVelocity(Fwd * Speed + Up * (40.f + 110.f * HouseThrowCharge));
		C->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-130.f, 130.f), FMath::FRandRange(-130.f, 130.f), FMath::FRandRange(-130.f, 130.f)));
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: threw house object %s charge=%.2f"), *A->GetName(), HouseThrowCharge);
	}
	HeldHouseObject = nullptr;
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
}

void ANWSStoryPlayerController::SetupHouseMirrors()
{
	if (MirrorCaptureActors.Num() > 0) { return; }
	UMaterialInterface* MirrorMat = LoadStoryMat(TEXT("M_StoryMirror"));
	if (!MirrorMat)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS HOUSE: mirror material is missing."));
		return;
	}
	for (int32 i = 0; i < MirrorCenters.Num(); ++i)
	{
		int32 RTWidth = 768;
		int32 RTHeight = 768;
		if (MirrorPlanes.IsValidIndex(i) && MirrorPlanes[i])
		{
			const FVector Scale = MirrorPlanes[i]->GetActorScale3D();
			const float MirrorWidth = FMath::Max(Scale.Y * 100.f, 1.f);
			const float MirrorHeight = FMath::Max(Scale.Z * 100.f, 1.f);
			RTHeight = FMath::Clamp(FMath::RoundToInt(RTWidth * MirrorHeight / MirrorWidth), 256, 1536);
		}
		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this, *FString::Printf(TEXT("StoryMirrorRT%d"), i));
		RT->RenderTargetFormat = RTF_RGBA8;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(RTWidth, RTHeight);
		RT->UpdateResourceImmediate(true);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.ObjectFlags |= RF_Transient;
		ASceneCapture2D* CapActor = GetWorld()->SpawnActor<ASceneCapture2D>(
			ASceneCapture2D::StaticClass(), FTransform::Identity, P);
		if (!CapActor) { continue; }
		if (USceneCaptureComponent2D* Cap = CapActor->GetCaptureComponent2D())
		{
			Cap->SetMobility(EComponentMobility::Movable);
			Cap->TextureTarget = RT;
			Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			Cap->bCaptureEveryFrame = false;
			Cap->bCaptureOnMovement = false;
			Cap->bAlwaysPersistRenderingState = true;
			Cap->FOVAngle = 86.f;
			Cap->bEnableClipPlane = true;
			Cap->ClipPlaneBase = MirrorCenters[i];
			Cap->ClipPlaneNormal = MirrorNormals[i];
		}
		MirrorCaptureActors.Add(CapActor);
		MirrorTargets.Add(RT);
		if (MirrorPlanes.IsValidIndex(i) && MirrorPlanes[i])
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(MirrorMat, this);
			if (MID)
			{
				MID->SetTextureParameterValue(FName(TEXT("MirrorTexture")), RT);
				MirrorPlanes[i]->GetStaticMeshComponent()->SetMaterial(0, MID);
				MirrorMaterials.Add(MID);
			}
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: mirrors initialised: %d"), MirrorCaptureActors.Num());
}

void ANWSStoryPlayerController::UpdateHouseMirrors()
{
	if (!StoryPawn || MirrorCaptureActors.Num() != MirrorCenters.Num()) { return; }
	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	for (int32 i = 0; i < MirrorCaptureActors.Num(); ++i)
	{
		ASceneCapture2D* CapActor = MirrorCaptureActors[i];
		if (!CapActor) { continue; }
		USceneCaptureComponent2D* Cap = CapActor->GetCaptureComponent2D();
		if (!Cap) { continue; }
		const FVector P = MirrorCenters[i];
		const FVector N = MirrorNormals[i];
		const float D = FVector::DotProduct(CamLoc - P, N);
		const FVector RefPos = CamLoc - 2.f * N * D;
		if (!MirrorPlanes.IsValidIndex(i) || !MirrorPlanes[i]) { continue; }
		const FVector Scale = MirrorPlanes[i]->GetActorScale3D();
		const float MirrorWidth = FMath::Max(Scale.Y * 100.f, 1.f);
		const float MirrorHeight = FMath::Max(Scale.Z * 100.f, 1.f);
		// Frame the mirror itself from the reflected eye position. This keeps the
		// reflection cropped to the mirror (no ceiling/sky leaking into its top
		// edge) and independent of the player's current field of view.
		const FVector Forward = (P - RefPos).GetSafeNormal();
		FVector UpHint = FVector::UpVector;
		FVector Up = UpHint - Forward * FVector::DotProduct(UpHint, Forward);
		if (Up.SizeSquared() < 1e-4f)
		{
			Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
		}
		Up.Normalize();
		const FRotator CapRot = FRotationMatrix::MakeFromXZ(Forward, Up).Rotator();
		const FRotationMatrix Basis(CapRot);
		const FVector Right = Basis.GetUnitAxis(EAxis::Y);
		float MaxTanH = 0.f;
		float MaxTanV = 0.f;
		for (int32 Sy = -1; Sy <= 1; Sy += 2)
		{
			for (int32 Sz = -1; Sz <= 1; Sz += 2)
			{
				const FVector Corner = P + FVector(0.f, Sy * MirrorWidth * 0.5f, Sz * MirrorHeight * 0.5f);
				const FVector V = Corner - RefPos;
				const float Depth = FVector::DotProduct(V, Forward);
				if (Depth > 1.f)
				{
					MaxTanH = FMath::Max(MaxTanH, FMath::Abs(FVector::DotProduct(V, Right)) / Depth);
					MaxTanV = FMath::Max(MaxTanV, FMath::Abs(FVector::DotProduct(V, Up)) / Depth);
				}
			}
		}
		const float Aspect = MirrorWidth / MirrorHeight;
		const float TanHalfFov = FMath::Max(MaxTanH, MaxTanV * Aspect) * 1.02f;
		Cap->SetWorldLocationAndRotation(RefPos, CapRot);
		Cap->FOVAngle = FMath::Clamp(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Max(TanHalfFov, 0.03f))), 8.f, 120.f);
		Cap->CaptureScene();
	}
}

void ANWSStoryPlayerController::UpdateHouseDeviceAnimations(float DeltaSeconds)
{
	FridgeOpenAlpha = FMath::FInterpConstantTo(FridgeOpenAlpha, bFridgeOpen ? 1.f : 0.f, DeltaSeconds, 2.6f);
	FrontDoorOpenAlpha = FMath::FInterpConstantTo(FrontDoorOpenAlpha, bFrontDoorOpen ? 1.f : 0.f, DeltaSeconds, 1.9f);
	auto Ease = [](float U) { U = FMath::Clamp(U, 0.f, 1.f); return U * U * (3.f - 2.f * U); };
	auto RotatePart = [&](AActor* Actor, const FVector& Hinge, const FVector& ClosedCenter, float AngleDeg)
	{
		if (!Actor) { return; }
		const float Rad = FMath::DegreesToRadians(AngleDeg);
		const FVector Rel = ClosedCenter - Hinge;
		const FVector Turned(Rel.X * FMath::Cos(Rad) - Rel.Y * FMath::Sin(Rad),
			Rel.X * FMath::Sin(Rad) + Rel.Y * FMath::Cos(Rad), Rel.Z);
		Actor->SetActorLocationAndRotation(Hinge + Turned, FRotator(0.f, AngleDeg, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	};
	const float FridgeAngle = HouseFridgeBoxXRotation * Ease(FridgeOpenAlpha);
	RotatePart(FridgeDoorActor, HouseFridgeHinge, HouseFridgeClosedCenter, FridgeAngle);
	RotatePart(FridgeHandleActor, HouseFridgeHandleHinge, HouseFridgeHandleClosedCenter, FridgeAngle);
	RotatePart(FrontDoorActor, HouseFrontDoorHinge, HouseFrontDoorClosedCenter, HouseFrontDoorAngle * Ease(FrontDoorOpenAlpha));
}

void ANWSStoryPlayerController::TickHouseKnifeVision(float DeltaSeconds)
{
	if (!bKnifeVisionActive || !StoryPawn || !HeldHouseObject)
	{
		bKnifeVisionActive = false;
		return;
	}
	KnifeVisionTime += DeltaSeconds;
	AActor* Knife = HeldHouseObject;
	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Fwd = CamRot.Vector();
	const FVector Right = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Y);
	const FVector Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
	FVector Origin, Extent;
	Knife->GetActorBounds(false, Origin, Extent);
	const float Radius = Extent.Size();
	const float HoldDist = FMath::Max(60.f, Radius + 28.f);
	const float HoldSide = Radius * 0.35f + 8.f;
	auto Ease = [](float U) { U = FMath::Clamp(U, 0.f, 1.f); return U * U * (3.f - 2.f * U); };
	const float U = Ease(KnifeVisionTime / 2.3f);
	const float HoldWave = FMath::Clamp((KnifeVisionTime - 2.3f) / 0.8f, 0.f, 1.f);
	const float Dist = FMath::Lerp(HoldDist, 52.f, U) - 1.2f * U * HoldWave;
	const float Side = FMath::Lerp(HoldSide, 2.5f, U) + 0.35f * FMath::Sin(KnifeVisionTime * 0.8f) * U;
	const float UpOff = FMath::Lerp(-HoldSide, -4.f, U) + 0.45f * FMath::Sin(KnifeVisionTime * 1.1f) * U;
	const float YawOff = FMath::Lerp(0.f, 74.f, U) + 1.1f * FMath::Sin(KnifeVisionTime * 0.72f) * U;
	const float PitchOff = FMath::Lerp(0.f, -6.f, U) + 0.7f * FMath::Sin(KnifeVisionTime * 1.25f) * U;
	const float RollOff = FMath::Lerp(0.f, 8.f, U) + 1.2f * FMath::Sin(KnifeVisionTime * 0.61f) * U;
	const FVector Loc = CamLoc + Fwd * Dist + Right * Side + Up * UpOff;
	const FRotator Rot(CamRot.Pitch + PitchOff, CamRot.Yaw + YawOff, CamRot.Roll + RollOff);
	Knife->SetActorLocationAndRotation(Loc, Rot, false, nullptr, ETeleportType::TeleportPhysics);
	const float T = FMath::Clamp(KnifeVisionTime / 10.f, 0.f, 1.f);
	HouseVisionDarkness = 0.82f * FMath::Pow(T, 1.2f);
	// Let the clean theme sink under a progressively louder, slowing, corrupted copy.
	const float Warp = Ease(FMath::Clamp((KnifeVisionTime - 0.35f) / 7.8f, 0.f, 1.f));
	if (HouseThemeAudio)
	{
		HouseThemeAudio->SetVolumeMultiplier(FMath::Lerp(0.92f, 0.12f, Warp));
		HouseThemeAudio->SetPitchMultiplier(1.0f);
	}
	if (HouseThemeDistortedAudio)
	{
		HouseThemeDistortedAudio->SetVolumeMultiplier(FMath::Lerp(0.05f, 0.94f, Warp));
		HouseThemeDistortedAudio->SetPitchMultiplier(FMath::Lerp(1.0f, 0.84f, Warp));
	}
	if (KnifeVisionTime >= 10.f)
	{
		Knife->SetActorHiddenInGame(true);
		HeldHouseObject = nullptr;
		bKnifeVisionActive = false;
		KnifeVisionEndTime = HouseTime;
		HouseVisionDarkness = 0.82f;
		bHouseChargingThrow = false;
		HouseThrowCharge = 0.f;
		if (HouseThemeDistortedAudio)
		{
			HouseThemeDistortedAudio->Stop();
			HouseThemeDistortedAudio->DestroyComponent();
			HouseThemeDistortedAudio = nullptr;
		}
		if (HouseThemeAudio)
		{
			HouseThemeAudio->SetVolumeMultiplier(0.92f);
			HouseThemeAudio->SetPitchMultiplier(1.0f);
		}
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: knife gaze finished after 10.0s; knife hidden; screen returns to normal."));
	}
}

void ANWSStoryPlayerController::PlaceHeldQuestItem()
{
	const EHouseQuestItem Kind = HeldQuestItem;
	if (Kind == EHouseQuestItem::None) { return; }
	if (AimedHouseInteract == EHouseInteractKind::Backpack)
	{
		int32 BookIndex = INDEX_NONE;
		if (Kind == EHouseQuestItem::Algebra) { BookIndex = 0; }
		else if (Kind == EHouseQuestItem::Literature) { BookIndex = 1; }
		else if (Kind == EHouseQuestItem::History) { BookIndex = 2; }
		if (BookIndex == INDEX_NONE || !TextbookActors.IsValidIndex(BookIndex)) { return; }
		if (AActor* Book = TextbookActors[BookIndex])
		{
			Book->SetActorHiddenInGame(true);
		}
		if (BookIndex == 0) { bBook1Placed = true; }
		else if (BookIndex == 1) { bBook2Placed = true; }
		else { bBook3Placed = true; }
		HeldHouseObject = nullptr;
		HeldQuestItem = EHouseQuestItem::None;
		bHouseChargingThrow = false;
		HouseThrowCharge = 0.f;
		AimedHouseIndex = INDEX_NONE;
		AimedHouseInteract = EHouseInteractKind::None;
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: textbook %d placed in backpack (%d/3)."), BookIndex + 1,
			(bBook1Placed ? 1 : 0) + (bBook2Placed ? 1 : 0) + (bBook3Placed ? 1 : 0));
		if (bBook1Placed && bBook2Placed && bBook3Placed && QuestStage == 0)
		{
			QuestStage = 1;
			UE_LOG(LogNWS, Log, TEXT("NWS STORY: backpack is packed; new objective = breakfast."));
		}
		return;
	}
	if (AimedHouseInteract != EHouseInteractKind::PrepStation) { return; }

	AActor* Target = nullptr;
	FVector Loc = FVector::ZeroVector;
	FRotator Rot = FRotator::ZeroRotator;
	const bool bIsBoard = Kind == EHouseQuestItem::Board;
	const bool bIsKnife = Kind == EHouseQuestItem::Knife;
	const bool bIsBread = Kind == EHouseQuestItem::Bread;
	const bool bIsButter = Kind == EHouseQuestItem::Butter;
	if (bIsBoard)
	{
		Target = BoardActor;
		Loc = FVector(338.f, 782.f, HousePrepSurfaceZ + 1.3f);
		Rot = FRotator(0.f, 0.f, 0.f);
	}
	else if (bIsKnife)
	{
		Target = QuestKnifeActor;
		Loc = FVector(324.f, 780.f, HousePrepSurfaceZ + 2.6f + 1.8f);
		Rot = FRotator(0.f, 18.f, 90.f);
	}
	else if (bIsBread)
	{
		Target = BreadActor;
		Loc = FVector(350.f, 789.f, HousePrepSurfaceZ + 2.6f + 8.5f);
		Rot = FRotator(0.f, -8.f, 0.f);
	}
	else if (bIsButter)
	{
		Target = ButterActor;
		Loc = FVector(352.f, 771.f, HousePrepSurfaceZ + 2.6f + 3.75f);
		Rot = FRotator(0.f, -8.f, 0.f);
	}
	else { return; }
	if (!Target) { return; }
	Target->SetActorHiddenInGame(false);
	if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(Target->GetComponentByClass(UStaticMeshComponent::StaticClass())))
	{
		C->SetSimulatePhysics(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Target->SetActorLocationAndRotation(Loc, Rot, false, nullptr, ETeleportType::TeleportPhysics);
	if (bIsBoard) { bBoardPlaced = true; }
	else if (bIsKnife) { bKnifePlaced = true; }
	else if (bIsBread) { bBreadPlaced = true; }
	else if (bIsButter) { bButterPlaced = true; }
	HeldHouseObject = nullptr;
	HeldQuestItem = EHouseQuestItem::None;
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
	AimedHouseIndex = INDEX_NONE;
	AimedHouseInteract = EHouseInteractKind::None;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: ingredient placed on kitchen table (%d/4)."),
		(bBoardPlaced ? 1 : 0) + (bKnifePlaced ? 1 : 0) + (bBreadPlaced ? 1 : 0) + (bButterPlaced ? 1 : 0));
}

void ANWSStoryPlayerController::EatSandwich()
{
	if (HeldQuestItem != EHouseQuestItem::Sandwich) { return; }
	if (SandwichActor)
	{
		SandwichActor->SetActorHiddenInGame(true);
		if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(SandwichActor->GetComponentByClass(UStaticMeshComponent::StaticClass())))
		{
			C->SetSimulatePhysics(false);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	HeldHouseObject = nullptr;
	HeldQuestItem = EHouseQuestItem::None;
	bSandwichEaten = true;
	SandwichCraftProgress = 0.f;
	bHouseChargingThrow = false;
	HouseThrowCharge = 0.f;
	AimedHouseIndex = INDEX_NONE;
	AimedHouseInteract = EHouseInteractKind::None;
	if (QuestStage == 1) { QuestStage = 2; }
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: sandwich eaten; new objective = open the front door and leave."));
}

void ANWSStoryPlayerController::ToggleHouseFridge()
{
	bFridgeOpen = !bFridgeOpen;
	if (ButterActor && !bButterPlaced && HeldQuestItem != EHouseQuestItem::Butter)
	{
		ButterActor->SetActorHiddenInGame(!bFridgeOpen);
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: fridge %s."), bFridgeOpen ? TEXT("opened") : TEXT("closed"));
}

void ANWSStoryPlayerController::OpenHouseFrontDoor()
{
	if (bFrontDoorOpen) { return; }
	bFrontDoorOpen = true;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: front door opened."));
}

void ANWSStoryPlayerController::StartHouseOutro()
{
	if (bHouseOutroActive || bHouseCutsceneActive || bHouseEndingShown) { return; }
	bHouseOutroActive = true;
	bHouseCutsceneActive = false;
	HouseOutroStartTime = HouseTime;
	HouseCutsceneElapsed = 0.f;
	HouseCutsceneSkipHold = 0.f;
	HouseCutsceneLoggedShot = -1;
	if (HouseThemeAudio && HouseThemeAudio->IsPlaying())
	{
		HouseThemeAudio->FadeOut(4.2f, 0.f);
	}
	if (StoryPawn)
	{
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: Sarmat has left the house. Five-second fade before the school cutscene begins."));
}

void ANWSStoryPlayerController::StartSchoolCutscene()
{
	if (!bHouseOutroActive || bHouseCutsceneActive) { return; }
	bHouseCutsceneActive = true;
	HouseCutsceneElapsed = 0.f;
	HouseCutsceneSkipHold = 0.f;
	HouseCutsceneLoggedShot = -1;
	if (SchoolPianoSound)
	{
		SchoolPianoAudio = UGameplayStatics::SpawnSound2D(this, SchoolPianoSound, 0.86f, 1.f, 0.f, nullptr, false, false);
		UE_LOG(LogNWS, Log, TEXT("NWS STORY: school cutscene started; piano playing=%d."),
			SchoolPianoAudio && SchoolPianoAudio->IsPlaying() ? 1 : 0);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS STORY: school cutscene started, but the piano sound is missing."));
	}
}

void ANWSStoryPlayerController::FinishSchoolCutscene(bool bSkipped)
{
	if (!bHouseOutroActive) { return; }
	if (SchoolPianoAudio)
	{
		SchoolPianoAudio->Stop();
		SchoolPianoAudio->DestroyComponent();
		SchoolPianoAudio = nullptr;
	}
	bHouseCutsceneActive = false;
	bHouseOutroActive = false;
	HouseCutsceneSkipHold = 0.f;
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: school cutscene finished (skipped=%d)."), bSkipped ? 1 : 0);
	OpenForestScene();
}

void ANWSStoryPlayerController::OpenForestScene()
{
	if (bReturningToMenu) { return; }
	StopStoryAudio();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: school cutscene is over; opening L_StoryForest at the school gates."));
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryForest")), true,
		TEXT("game=/Script/NWS.NWSStoryGameMode"));
}

void ANWSStoryPlayerController::TickHouseOutro(float DeltaSeconds)
{
	if (!bHouseOutroActive) { return; }
	if (!bHouseCutsceneActive)
	{
		if (HouseTime - HouseOutroStartTime >= HouseOutroFadeDuration)
		{
			StartSchoolCutscene();
		}
		else
		{
			UpdateHouseHudSnapshot();
			return;
		}
	}
	HouseCutsceneElapsed += DeltaSeconds;
	int32 Shot = 0;
	float Local = HouseCutsceneElapsed;
	while (Shot < SchoolCutsceneShotCount - 1 && Local >= SchoolCutsceneShots[Shot].Duration)
	{
		Local -= SchoolCutsceneShots[Shot].Duration;
		++Shot;
	}
	if (Shot != HouseCutsceneLoggedShot)
	{
		HouseCutsceneLoggedShot = Shot;
		UE_LOG(LogNWS, Log, TEXT("NWS CUTSCENE: shot=%d elapsed=%.2f."), Shot, HouseCutsceneElapsed);
	}
	if (IsInputKeyDown(EKeys::X))
	{
		HouseCutsceneSkipHold += DeltaSeconds;
		if (HouseCutsceneSkipHold >= 1.0f)
		{
			FinishSchoolCutscene(true);
			return;
		}
	}
	else
	{
		HouseCutsceneSkipHold = 0.f;
	}
	if (HouseCutsceneElapsed >= SchoolCutsceneTotalDuration)
	{
		FinishSchoolCutscene(false);
		return;
	}
	UpdateHouseHudSnapshot();
}

void ANWSStoryPlayerController::StartHouseEnding()
{
	if (bHouseEndingShown) { return; }
	bHouseEndingShown = true;
	HouseEndingStartedAt = HouseTime;
	if (StoryPawn)
	{
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: house ending card shown (КОНЕЦ ПЕРВОЙ ГЛАВЫ...)."));
}

void ANWSStoryPlayerController::LogHouseDevState(float DeltaSeconds)
{
	HouseLogAccum += DeltaSeconds;
	if (HouseLogAccum < 0.35f || !StoryPawn) { return; }
	HouseLogAccum = 0.f;
	const FRotator R = GetControlRotation();
	const FVector L = StoryPawn->GetActorLocation();
	FString Aimed = TEXT("-");
	if (HousePickables.IsValidIndex(AimedHouseIndex) && HousePickables[AimedHouseIndex])
	{
		Aimed = HousePickables[AimedHouseIndex]->GetName();
	}
	UE_LOG(LogNWS, Log, TEXT("NWS HOUSE DEV: pos=(%.0f,%.0f,%.0f) yaw=%.1f pitch=%.1f aimed=%s"),
		L.X, L.Y, L.Z, R.Yaw, R.Pitch, *Aimed);
	UE_LOG(LogNWS, Log, TEXT("NWS QUEST DEV: stage=%d held=%d interact=%d books=%d%d%d items=%d%d%d%d sandwich=%d fridge=%d frontdoor=%d vision=%d knifeT=%.2f dark=%.2f progress=%.2f music=%d distVol=%.2f cleanVol=%.2f distPlaying=%d"),
		QuestStage, (int32)HeldQuestItem, (int32)AimedHouseInteract,
		bBook1Placed ? 1 : 0, bBook2Placed ? 1 : 0, bBook3Placed ? 1 : 0,
		bBoardPlaced ? 1 : 0, bKnifePlaced ? 1 : 0, bBreadPlaced ? 1 : 0, bButterPlaced ? 1 : 0,
		bSandwichMade ? 1 : 0, bFridgeOpen ? 1 : 0, bFrontDoorOpen ? 1 : 0, bKnifeVisionActive ? 1 : 0,
		KnifeVisionTime, HouseVisionDarkness, SandwichCraftProgress,
		HouseThemeAudio && HouseThemeAudio->IsPlaying() ? 1 : 0,
		HouseThemeDistortedAudio ? HouseThemeDistortedAudio->VolumeMultiplier : 0.f,
		HouseThemeAudio ? HouseThemeAudio->VolumeMultiplier : 0.f,
		HouseThemeDistortedAudio && HouseThemeDistortedAudio->IsPlaying() ? 1 : 0);
}

void ANWSStoryPlayerController::TickHouse(float DeltaSeconds)
{
	if (bReturningToMenu || !StoryPawn || !StoryHudWidget.IsValid()) { return; }
	HouseTime += DeltaSeconds;
	if (!bHouseWakeFinished)
	{
		UpdateHouseWakeCamera(HouseTime);
		if (!bHousePantStarted && HouseTime >= 1.15f)
		{
			bHousePantStarted = true;
			if (PantSound)
			{
				PantAudio = UGameplayStatics::SpawnSound2D(this, PantSound, 0.30f, 1.f, 0.f, nullptr, false, false);
			}
		}
		if (HouseTime >= HouseWakeDuration)
		{
			bHouseWakeFinished = true;
			if (StoryPawn)
			{
				StoryPawn->SetWakeView(false, FVector::ZeroVector, FRotator::ZeroRotator);
				StoryPawn->SetActorRotation(FRotator::ZeroRotator);
				StoryPawn->SetMirrorBodyVisible(true);
			}
			SetControlRotation(FRotator::ZeroRotator);
			if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
				Movement->MaxWalkSpeed = HouseWalkSpeed;
			}
			if (!bHouseThemeStarted)
			{
				bHouseThemeStarted = true;
				if (HouseThemeSound)
				{
					// Start immediately at an audible level. The previous near-silent
					// SpawnSound2D + FadeIn combination never became audible in play.
					HouseThemeStartHouseTime = HouseTime;
					HouseThemeDistortedAudio = nullptr;
					HouseThemeAudio = UGameplayStatics::SpawnSound2D(this, HouseThemeSound, 0.92f, 1.f, 0.f, nullptr, false, false);
					UE_LOG(LogNWS, Log, TEXT("NWS STORY: house exploration theme started (Слишком тихо, 2:00 loop), playing=%d."),
						HouseThemeAudio && HouseThemeAudio->IsPlaying() ? 1 : 0);
				}
			}
			UE_LOG(LogNWS, Log, TEXT("NWS STORY: wake sequence finished; house controls enabled."));
		}
		UpdateHouseMirrors();
		UpdateHouseHudSnapshot();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	if (bHouseOutroActive)
	{
		TickHouseOutro(DeltaSeconds);
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}
	if (bHouseEndingShown)
	{
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			ReturnToMainMenu();
			return;
		}
		UpdateHouseHudSnapshot();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	// Developer cheat: typing 123123 while exploring the house completes every task.
	// All objects are put away, the sandwich is considered eaten, the bag is packed,
	// and the front door unlocks and starts swinging open. Sarmat still has to step out.
	if (!bKnifeVisionActive)
	{
		bool bCheatDigit = false;
		if (WasInputKeyJustPressed(EKeys::One) || WasInputKeyJustPressed(EKeys::NumPadOne)) { HouseCheatBuffer.AppendChar(TEXT('1')); bCheatDigit = true; }
		if (WasInputKeyJustPressed(EKeys::Two) || WasInputKeyJustPressed(EKeys::NumPadTwo)) { HouseCheatBuffer.AppendChar(TEXT('2')); bCheatDigit = true; }
		if (WasInputKeyJustPressed(EKeys::Three) || WasInputKeyJustPressed(EKeys::NumPadThree)) { HouseCheatBuffer.AppendChar(TEXT('3')); bCheatDigit = true; }
		if (bCheatDigit)
		{
			if (HouseCheatBuffer.Len() > 12) { HouseCheatBuffer.RightChopInline(HouseCheatBuffer.Len() - 12); }
			if (HouseCheatBuffer.EndsWith(TEXT("123123")))
			{
				HouseCheatBuffer.Reset();
				bHouseCheatAllDone = true;
				HeldHouseObject = nullptr;
				HeldQuestItem = EHouseQuestItem::None;
				bHouseChargingThrow = false;
				HouseThrowCharge = 0.f;
				AimedHouseIndex = INDEX_NONE;
				AimedHouseInteract = EHouseInteractKind::None;
				SandwichCraftProgress = 0.f;
				// Put every textbook and breakfast item away, exactly as if it had been used.
				for (AActor* Book : TextbookActors) { if (Book) { Book->SetActorHiddenInGame(true); } }
				for (AActor* Pickable : HousePickables) { if (Pickable) { Pickable->SetActorHiddenInGame(true); } }
				for (AActor* Used : { static_cast<AActor*>(BoardActor.Get()), static_cast<AActor*>(QuestKnifeActor.Get()),
					static_cast<AActor*>(BreadActor.Get()), static_cast<AActor*>(ButterActor.Get()), static_cast<AActor*>(SandwichActor.Get()) })
				{
					if (Used) { Used->SetActorHiddenInGame(true); }
				}
				bBook1Placed = bBook2Placed = bBook3Placed = true;
				bBoardPlaced = bKnifePlaced = bBreadPlaced = bButterPlaced = true;
				bSandwichMade = true;
				bSandwichEaten = true;
				bKnifeVisionSeen = true;
				KnifeVisionEndTime = -1.f;
				HouseVisionDarkness = 0.f;
				bFridgeOpen = false;
				QuestStage = 2;
				OpenHouseFrontDoor();
				UE_LOG(LogNWS, Log, TEXT("NWS CHEAT: house code '123123' accepted — backpack packed, breakfast eaten, all objectives completed, front door opening."));
			}
		}
	}
	if (KnifeVisionEndTime >= 0.f)
	{
		const float Rem = 1.f - (HouseTime - KnifeVisionEndTime) / 0.35f;
		if (Rem <= 0.f)
		{
			KnifeVisionEndTime = -1.f;
			HouseVisionDarkness = 0.f;
		}
		else
		{
			HouseVisionDarkness = 0.82f * FMath::Clamp(Rem, 0.f, 1.f);
		}
	}
	if (bKnifeVisionActive)
	{
		TickHouseKnifeVision(DeltaSeconds);
		UpdateHouseHudSnapshot();
		UpdateHouseMirrors();
		if (bDevAutoHouse) { LogHouseDevState(DeltaSeconds); }
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}
	UpdateHouseDeviceAnimations(DeltaSeconds);
	if (bDevHouseOutro && !bHouseOutroActive && !bHouseEndingShown)
	{
		StartHouseOutro();
		UpdateHouseHudSnapshot();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	if (bDevHouseTour)
	{
		UpdateDevHouseTour(DeltaSeconds);
		UpdateHouseHudSnapshot();
		StoryPawn->SetMirrorBodyWalking(false);
		UpdateHouseMirrors();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}
	float MouseX = 0.f, MouseY = 0.f;
	GetInputMouseDelta(MouseX, MouseY);
	if (MouseX != 0.f || MouseY != 0.f)
	{
		FRotator R = GetControlRotation();
		const float Sensitivity = HouseMouseSens * MouseSensitivityScale;
		R.Yaw += MouseX * Sensitivity;
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + MouseY * Sensitivity, -72.f, 72.f);
		R.Roll = 0.f;
		SetControlRotation(R);
	}
	const float ForwardAxis = (IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
	const float RightAxis = (IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	if (ForwardAxis != 0.f || RightAxis != 0.f)
	{
		const FRotationMatrix YawMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f));
		StoryPawn->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), ForwardAxis);
		StoryPawn->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), RightAxis);
	}
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		const bool bRun = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Movement->MaxWalkSpeed = bRun ? HouseRunSpeed : HouseWalkSpeed;
	}
	if (WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		StoryPawn->Jump();
	}

	if (HeldHouseObject)
	{
		FVector CamLoc;
		FRotator CamRot;
		GetPlayerViewPoint(CamLoc, CamRot);
		const FVector Fwd = CamRot.Vector();
		const FVector Right = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Y);
		const FVector Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
		FVector Origin, Extent;
		HeldHouseObject->GetActorBounds(false, Origin, Extent);
		const float Radius = Extent.Size();
		const FVector HoldLoc = CamLoc + Fwd * FMath::Max(60.f, Radius + 28.f)
			+ Right * (Radius * 0.35f + 8.f) - Up * (Radius * 0.35f + 8.f);
		HeldHouseObject->SetActorLocationAndRotation(HoldLoc, CamRot, false, nullptr, ETeleportType::TeleportPhysics);
		if (HeldQuestItem != EHouseQuestItem::None)
		{
			bHouseChargingThrow = false;
			HouseThrowCharge = 0.f;
		}
		else if (!bHouseChargingThrow && WasInputKeyJustPressed(EKeys::RightMouseButton))
		{
			bHouseChargingThrow = true;
			HouseThrowCharge = 0.f;
		}
		if (HeldQuestItem == EHouseQuestItem::None && bHouseChargingThrow)
		{
			if (IsInputKeyDown(EKeys::RightMouseButton))
			{
				HouseThrowCharge = FMath::Min(1.f, HouseThrowCharge + DeltaSeconds / 1.1f);
			}
			if (WasInputKeyJustReleased(EKeys::RightMouseButton))
			{
				ThrowHeldHouseObject();
			}
		}
	}
	else
	{
		bHouseChargingThrow = false;
		HouseThrowCharge = 0.f;
	}

	UpdateHouseHudSnapshot();

	// LMB while holding the finished sandwich.
	if (HeldQuestItem == EHouseQuestItem::Sandwich && WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		EatSandwich();
		UpdateHouseHudSnapshot();
	}

	// Hold F at the kitchen preparation place to assemble the sandwich.
	const int32 IngredientsPlaced = (bBoardPlaced ? 1 : 0) + (bKnifePlaced ? 1 : 0)
		+ (bBreadPlaced ? 1 : 0) + (bButterPlaced ? 1 : 0);
	if (AimedHouseInteract == EHouseInteractKind::PrepStation && HeldQuestItem == EHouseQuestItem::None
		&& QuestStage == 1 && IngredientsPlaced >= 4 && !bSandwichMade)
	{
		if (IsInputKeyDown(EKeys::F))
		{
			SandwichCraftProgress = FMath::Min(1.f, SandwichCraftProgress + DeltaSeconds / 1.8f);
			if (SandwichCraftProgress >= 1.f)
			{
				bSandwichMade = true;
				AActor* UsedUp[] = { BoardActor.Get(), QuestKnifeActor.Get(), BreadActor.Get(), ButterActor.Get() };
				for (AActor* A : UsedUp)
				{
					if (A) { A->SetActorHiddenInGame(true); }
				}
				if (SandwichActor)
				{
					SandwichActor->SetActorHiddenInGame(false);
					SandwichActor->SetActorLocation(FVector(338.f, 782.f, HousePrepSurfaceZ + 8.4f), false, nullptr, ETeleportType::TeleportPhysics);
				}
				UE_LOG(LogNWS, Log, TEXT("NWS STORY: hold-F preparation complete; sandwich is ready on the kitchen table."));
				UpdateHouseHudSnapshot();
			}
		}
		else
		{
			SandwichCraftProgress = 0.f;
		}
	}
	else if (AimedHouseInteract != EHouseInteractKind::PrepStation)
	{
		SandwichCraftProgress = 0.f;
	}

	if (AimedHouseInteract != EHouseInteractKind::None && WasInputKeyJustPressed(EKeys::F))
	{
		switch (AimedHouseInteract)
		{
		case EHouseInteractKind::Pickable:
			if (HousePickables.IsValidIndex(AimedHouseIndex))
			{
				PickUpHouseObject(HousePickables[AimedHouseIndex]);
			}
			break;
		case EHouseInteractKind::Backpack:
			PlaceHeldQuestItem();
			break;
		case EHouseInteractKind::PrepStation:
			if (HeldQuestItem != EHouseQuestItem::None) { PlaceHeldQuestItem(); }
			break;
		case EHouseInteractKind::Fridge:
			ToggleHouseFridge();
			break;
		case EHouseInteractKind::FrontDoor:
			OpenHouseFrontDoor();
			break;
		default:
			break;
		}
		UpdateHouseHudSnapshot();
	}

	// The story ends once Sarmat has actually walked out through the opened front door.
	if (QuestStage == 2 && bFrontDoorOpen && StoryPawn)
	{
		const FVector P = StoryPawn->GetActorLocation();
		if (P.Y < -45.f && P.X > 600.f && P.X < 840.f)
		{
			StartHouseOutro();
			UpdateHouseHudSnapshot();
			StoryPawn->SetMirrorBodyWalking(false);
			UpdateHouseMirrors();
			StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
			return;
		}
	}

	StoryPawn->SetMirrorBodyWalking(StoryPawn->GetVelocity().Size2D() > 30.f);
	if (bHouseWakeFinished)
	{
		UpdateHouseMirrors();
	}
	if (bDevAutoHouse)
	{
		LogHouseDevState(DeltaSeconds);
	}
	StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
}

void ANWSStoryPlayerController::UpdateDevHouseTour(float DeltaSeconds)
{
	if (!StoryPawn || !bHouseWakeFinished) { return; }
	struct FTourStop
	{
		const TCHAR* Name;
		FVector Eye;
		FVector Target;
	};
	static const FTourStop Stops[] = {
		{TEXT("bedroom_from_door"), FVector(430.f, 200.f, 158.f), FVector(140.f, 280.f, 60.f)},
		{TEXT("bedroom_desk_window"), FVector(300.f, 250.f, 158.f), FVector(360.f, 45.f, 105.f)},
		{TEXT("bedroom_mirror"), FVector(320.f, 250.f, 158.f), FVector(493.f, 232.f, 165.f)},
		{TEXT("hall"), FVector(650.f, 140.f, 158.f), FVector(650.f, 420.f, 105.f)},
		{TEXT("kitchen_island"), FVector(590.f, 560.f, 158.f), FVector(330.f, 780.f, 85.f)},
		{TEXT("kitchen_sink"), FVector(470.f, 760.f, 158.f), FVector(140.f, 1090.f, 95.f)},
		{TEXT("dining_nook"), FVector(1180.f, 670.f, 158.f), FVector(1275.f, 535.f, 90.f)},
		{TEXT("living_tv"), FVector(1120.f, 960.f, 158.f), FVector(1210.f, 1130.f, 130.f)},
		{TEXT("living_sofa"), FVector(1380.f, 920.f, 158.f), FVector(1180.f, 780.f, 75.f)},
		{TEXT("parents_room"), FVector(865.f, 360.f, 158.f), FVector(1055.f, 115.f, 68.f)},
		{TEXT("bathroom"), FVector(1425.f, 385.f, 158.f), FVector(1490.f, 170.f, 85.f)},
		{TEXT("bathroom_vanity"), FVector(1470.f, 315.f, 158.f), FVector(1308.f, 315.f, 150.f)},
		{TEXT("toilet"), FVector(825.f, 552.f, 158.f), FVector(975.f, 468.f, 52.f)},
		{TEXT("front_yard"), FVector(720.f, -620.f, 165.f), FVector(720.f, -10.f, 120.f)},
		{TEXT("street"), FVector(980.f, -1180.f, 170.f), FVector(800.f, -50.f, 135.f)},
		{TEXT("street_left"), FVector(600.f, -1900.f, 185.f), FVector(-900.f, 100.f, 110.f)},
		{TEXT("street_right"), FVector(600.f, -1900.f, 185.f), FVector(2600.f, 100.f, 110.f)},
		{TEXT("backyard"), FVector(720.f, 1620.f, 170.f), FVector(435.f, 1310.f, 100.f)},
		{TEXT("backyard_wide"), FVector(950.f, 1900.f, 170.f), FVector(500.f, 1250.f, 110.f)},
		{TEXT("garage_front"), FVector(1960.f, -1150.f, 170.f), FVector(1960.f, -440.f, 130.f)},
	};
	const int32 NumStops = UE_ARRAY_COUNT(Stops);
	if (DevHouseStop >= NumStops)
	{
		return;
	}
	if (DevHouseStopTime == 0.f)
	{
		const FTourStop& Stop = Stops[DevHouseStop];
		StoryPawn->SetActorLocation(Stop.Eye - FVector(0.f, 0.f, 64.f), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector Dir = (Stop.Target - Stop.Eye).GetSafeNormal();
		FRotator R = Dir.Rotation();
		R.Roll = 0.f;
		SetControlRotation(R);
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
		UE_LOG(LogNWS, Log, TEXT("NWS HOUSE TOUR: %s"), Stop.Name);
	}
	DevHouseStopTime += DeltaSeconds;
	if (DevHouseStopTime >= 1.65f)
	{
		++DevHouseStop;
		DevHouseStopTime = 0.f;
	}
}
