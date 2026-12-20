// School forest: an endless, pathless taiga which rearranges itself behind Sarmat's back.
// The sequence starts at the gates after the cutscene, moves from bright day to night
// over ten real minutes, then ends with the 3D Slender Man and a television-static takeover.

#include "NWSStoryPlayerController.h"

#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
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
	const float ForestCellSize = 1800.f;
	const int32 ForestCellRadius = 3;
	const float ForestWalkSpeed = 300.f;
	const float ForestRunSpeed = 520.f;
	const float ForestMouseSens = 0.24f;
	const float ForestRevealRampSeconds = 5.f;
	// Keep the view through the open gate clear for the first few metres; the real forest wall
	// of the Fab trees then starts just ahead of Sarmat.
	const float ForestOpeningBoundaryX = 30.f;
	const float ForestDeepX = 1100.f;
	const FVector ForestStartLocation(-540.f, 0.f, 92.f);
	const float ForestGateX = -420.f;
	const float ForestLeaveGatesX = ForestGateX + 45.f; // just outside the open gate leaves
	const float ForestSchoolFrontX = -1850.f;
	// Native imported bounds of the Fab Mobile Trees Model: 24.196 m tall, crown 18.3 m wide, pivot on the ground.
	const float FabTreeNativeHeight = 2419.64f;

	struct FForestKit
	{
		UWorld* World = nullptr;
		UStaticMesh* Cube = nullptr;
		UStaticMesh* Cylinder = nullptr;
		UStaticMesh* Sphere = nullptr;
		UStaticMesh* Cone = nullptr;
		TArray<TObjectPtr<AStaticMeshActor>>* Collector = nullptr;

		AStaticMeshActor* Make(UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Center,
			const FVector& Scale, const FRotator& Rot, bool bCollide, bool bShadow)
		{
			if (!World || !Mesh) { return nullptr; }
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			P.ObjectFlags |= RF_Transient;
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, Center), P);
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
			if (Collector) { Collector->Add(A); }
			return A;
		}

		AStaticMeshActor* Box(float CX, float CY, float CZ, float SX, float SY, float SZ, UMaterialInterface* Mat,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cube, Mat, FVector(CX, CY, CZ), FVector(SX, SY, SZ) / 100.f, Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Cyl(float CX, float CY, float CZ, float Radius, float Height, UMaterialInterface* Mat,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Cylinder, Mat, FVector(CX, CY, CZ),
				FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f), Rot, bCollide, bShadow);
		}

		AStaticMeshActor* Ball(float CX, float CY, float CZ, float RX, float RY, float RZ, UMaterialInterface* Mat,
			bool bCollide = false, bool bShadow = true, const FRotator& Rot = FRotator::ZeroRotator)
		{
			return Make(Sphere, Mat, FVector(CX, CY, CZ),
				FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f), Rot, bCollide, bShadow);
		}

		AStaticMeshActor* ConeAt(float CX, float CY, float CZ, float Radius, float Height, UMaterialInterface* Mat,
			bool bShadow = true)
		{
			return Make(Cone, Mat, FVector(CX, CY, CZ), FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f),
				FRotator::ZeroRotator, false, bShadow);
		}
	};

	struct FForestBatch
	{
		TArray<FTransform> Trees;       // the actual Fab Mobile Trees Model instances
		TArray<FTransform> Trunks;      // invisible narrow collision proxies at the same feet
		TArray<FTransform> Rocks;
		TArray<FTransform> GroundPatches;
	};

	struct FForestTreeSpec
	{
		FVector2D Pos = FVector2D::ZeroVector;
		float TrunkRadius = 20.f;
	};

	float ForestSmooth(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(0.0001f, B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	uint32 ForestHash32(uint32 H, uint32 V)
	{
		H ^= V; H *= 16777619u; H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return H;
	}

	FIntPoint ForestCellOf(const FVector& P)
	{
		return FIntPoint(FMath::FloorToInt(P.X / ForestCellSize), FMath::FloorToInt(P.Y / ForestCellSize));
	}

	FVector2D ForestCellCenter(const FIntPoint& Cell)
	{
		return FVector2D((static_cast<float>(Cell.X) + 0.5f) * ForestCellSize,
			(static_cast<float>(Cell.Y) + 0.5f) * ForestCellSize);
	}

	bool IsForestProtected(float X, float Y, bool bDeep, bool bSchoolGone)
	{
		if (bSchoolGone) { return false; }
		// The school itself and its front steps stay in place: the forest never swallows the building.
		if (X > -2900.f && X < -1620.f && FMath::Abs(Y) < 900.f) { return true; }
		// Until Sarmat is well inside the wood the yard, gates and fence remain clear.
		if (!bDeep && X < ForestOpeningBoundaryX && FMath::Abs(Y) < 1250.f) { return true; }
		return false;
	}

	float ForestDistanceToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const float L2 = AB.SizeSquared();
		if (L2 < 0.001f) { return FVector2D::Distance(P, A); }
		const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / L2, 0.f, 1.f);
		return FVector2D::Distance(P, A + AB * T);
	}

	/**
	 * Deterministic forest for one 18 m cell. The visible trees are instances of the
	 * imported Fab "Mobile Trees Model"; hidden thin cylinders at their feet serve as
	 * cheap trunk collision (the huge leafy canopy must never block the player).
	 */
	void AppendForestCell(const FIntPoint& Cell, int32 Epoch, bool bDeep, bool bSchoolGone, FForestBatch& Batch)
	{
		uint32 H = 2166136261u;
		H = ForestHash32(H, static_cast<uint32>(Cell.X) * 2654435761u);
		H = ForestHash32(H, static_cast<uint32>(Cell.Y) * 40503u + 97u);
		H = ForestHash32(H, static_cast<uint32>(Epoch) * 2246822519u + 0x9e3779b9u);
		FRandomStream Rng(static_cast<int32>(H & 0x7fffffff));
		const FVector2D Center = ForestCellCenter(Cell);
		const float Half = ForestCellSize * 0.5f;

		// Big canopy trees from the Fab Mobile Trees Model.
		const int32 TreeTarget = 6 + Rng.RandRange(0, 2);
		for (int32 i = 0; i < TreeTarget; ++i)
		{
			const float X = Center.X + Rng.FRandRange(-Half + 110.f, Half - 110.f);
			const float Y = Center.Y + Rng.FRandRange(-Half + 110.f, Half - 110.f);
			const float HeightRoll = Rng.FRand();
			const float GirthRoll = Rng.FRand();
			const float Yaw = Rng.FRandRange(0.f, 360.f);
			const float SpinRoll = Rng.FRandRange(-8.f, 8.f);
			const float TiltRoll = Rng.FRandRange(-2.2f, 2.2f);
			if (IsForestProtected(X, Y, bDeep, bSchoolGone)) { continue; }
			const float DesiredHeight = FMath::Lerp(860.f, 1390.f, HeightRoll);
			const float UniformScale = DesiredHeight / FabTreeNativeHeight;
			Batch.Trees.Add(FTransform(FRotator(TiltRoll, Yaw, SpinRoll), FVector(X, Y, 0.f), FVector(UniformScale)));
			const float CollisionRadius = FMath::Lerp(18.f, 31.f, GirthRoll);
			const float ProxyHeight = 250.f;
			Batch.Trunks.Add(FTransform(FRotator::ZeroRotator, FVector(X, Y, ProxyHeight * 0.5f),
				FVector(CollisionRadius * 2.f / 100.f, CollisionRadius * 2.f / 100.f, ProxyHeight / 100.f)));
		}
		// Smaller young trees give the understory depth and make the wood feel ancient.
		const int32 SaplingTarget = 2 + Rng.RandRange(0, 2);
		for (int32 i = 0; i < SaplingTarget; ++i)
		{
			const float X = Center.X + Rng.FRandRange(-Half + 80.f, Half - 80.f);
			const float Y = Center.Y + Rng.FRandRange(-Half + 80.f, Half - 80.f);
			const float SizeRoll = Rng.FRand();
			const float Yaw = Rng.FRandRange(0.f, 360.f);
			const float TiltRoll = Rng.FRandRange(-3.f, 3.f);
			if (IsForestProtected(X, Y, bDeep, bSchoolGone)) { continue; }
			const float UniformScale = FMath::Lerp(0.14f, 0.255f, SizeRoll);
			Batch.Trees.Add(FTransform(FRotator(TiltRoll, Yaw, 0.f), FVector(X, Y, 0.f), FVector(UniformScale)));
		}

		const int32 RockTarget = 0; // keep the floor clean and organic under the Fab canopy
		for (int32 i = 0; i < RockTarget; ++i)
		{
			const float X = Center.X + Rng.FRandRange(-Half + 60.f, Half - 60.f);
			const float Y = Center.Y + Rng.FRandRange(-Half + 60.f, Half - 60.f);
			const float RX = Rng.FRandRange(20.f, 62.f);
			const float RY = Rng.FRandRange(18.f, 52.f);
			const float RZ = Rng.FRandRange(14.f, 36.f);
			const float Yaw = Rng.FRandRange(0.f, 360.f);
			if (IsForestProtected(X, Y, bDeep, bSchoolGone)) { continue; }
			Batch.Rocks.Add(FTransform(FRotator(Rng.FRandRange(-12.f, 12.f), Yaw, Rng.FRandRange(-10.f, 10.f)),
				FVector(X, Y, RZ * 0.62f), FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f)));
		}
		// The old dark moss blobs read as holes under the realistic canopy; the ground stays clean.
		const int32 PatchTarget = 0;
		for (int32 i = 0; i < PatchTarget; ++i)
		{
			const float X = Center.X + Rng.FRandRange(-Half, Half);
			const float Y = Center.Y + Rng.FRandRange(-Half, Half);
			const float RX = Rng.FRandRange(110.f, 260.f);
			const float RY = Rng.FRandRange(90.f, 220.f);
			const float RZ = Rng.FRandRange(4.f, 9.f);
			const float Yaw = Rng.FRandRange(0.f, 360.f);
			if (IsForestProtected(X, Y, bDeep, bSchoolGone)) { continue; }
			Batch.GroundPatches.Add(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, RZ * 0.28f),
				FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f)));
		}
	}

	template <typename T>
	T* LoadForestObject(const TCHAR* Path)
	{
		T* Obj = LoadObject<T>(nullptr, Path);
		if (!Obj) { UE_LOG(LogNWS, Warning, TEXT("NWS FOREST: missing asset %s"), Path); }
		return Obj;
	}

	UMaterialInterface* LoadForestMaterial(const TCHAR* Name)
	{
		const FString NameStr(Name);
		const FString Path = FString::Printf(TEXT("/Game/NWS/Story/%s.%s"), Name, Name);
		return LoadForestObject<UMaterialInterface>(*Path);
	}

	/** Tall, thin, deliberately blank-faced silhouette assembled from native 3D primitives. */
	void BuildSlenderMan(UWorld* World, AActor*& OutRoot, APointLight*& OutLight)
	{
		if (!World) { return; }
		UStaticMesh* Cube = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UStaticMesh* Sphere = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* Suit = LoadForestMaterial(TEXT("M_StorySlenderSuit"));
		UMaterialInterface* Shirt = LoadForestMaterial(TEXT("M_StorySlenderShirt"));
		UMaterialInterface* Skin = LoadForestMaterial(TEXT("M_StorySlenderWhite"));
		UMaterialInterface* Tie = LoadForestMaterial(TEXT("M_StorySlenderTie"));
		if (!Cube || !Cylinder || !Sphere || !Suit) { return; }

		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.ObjectFlags |= RF_Transient;
		AActor* Root = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(0.f, 0.f, -6000.f)), P);
		if (!Root) { return; }
		USceneComponent* RootScene = NewObject<USceneComponent>(Root, TEXT("SlenderRoot"));
		RootScene->SetMobility(EComponentMobility::Movable);
		Root->SetRootComponent(RootScene);
		RootScene->RegisterComponent();
		OutRoot = Root;

		auto AddPart = [&](UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Loc, const FVector& Scale, const FRotator& Rot)
		{
			if (!Mesh || !Mat) { return; }
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Root, NAME_None, RF_Transient);
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Mesh);
			C->SetMaterial(0, Mat);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(true);
			C->SetupAttachment(RootScene);
			C->SetRelativeLocation(Loc);
			C->SetRelativeRotation(Rot);
			C->SetRelativeScale3D(Scale);
			Root->AddInstanceComponent(C);
			C->RegisterComponent();
		};
		auto Box = [&](float X, float Y, float Z, float SX, float SY, float SZ, UMaterialInterface* Mat,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			AddPart(Cube, Mat, FVector(X, Y, Z), FVector(SX, SY, SZ) / 100.f, Rot);
		};
		auto Cyl = [&](float X, float Y, float Z, float Radius, float Height, UMaterialInterface* Mat,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			AddPart(Cylinder, Mat, FVector(X, Y, Z), FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f), Rot);
		};
		auto Ball = [&](float X, float Y, float Z, float RX, float RY, float RZ, UMaterialInterface* Mat,
			const FRotator& Rot = FRotator::ZeroRotator)
		{
			AddPart(Sphere, Mat, FVector(X, Y, Z), FVector(RX * 2.f / 100.f, RY * 2.f / 100.f, RZ * 2.f / 100.f), Rot);
		};

		// Local +X is the front of the figure (the shirt, tie and toes look toward the player).
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const float Y = 14.5f * Side;
			Box(8.f, Y, 5.f, 38.f, 18.f, 10.f, Suit);                       // polished black shoe
			Box(0.f, Y, 112.f, 21.f, 17.f, 166.f, Suit);                   // impossibly long trouser leg
			Box(1.f, 38.f * Side, 199.f, 17.f, 13.f, 224.f, Suit);         // sleeve hanging too low
			Box(1.f, 38.f * Side, 93.f, 14.f, 14.f, 9.f, Shirt);           // pale cuff
			Ball(4.f, 39.f * Side, 79.f, 6.5f, 7.2f, 20.f, Skin);          // elongated pale hand
			for (int32 F = -1; F <= 1; ++F)
			{
				Cyl(4.f + F * 3.4f, 40.f * Side, 44.f, 1.45f, 46.f, Skin); // long thin finger
			}
		}
		Box(0.f, 0.f, 182.f, 28.f, 49.f, 34.f, Suit);                      // narrow hips
		Box(0.f, 0.f, 255.f, 29.f, 53.f, 122.f, Suit);                     // jacket
		Box(0.f, 0.f, 307.f, 31.f, 67.f, 17.f, Suit);                      // shoulders
		Box(14.7f, 0.f, 280.f, 2.4f, 19.f, 53.f, Shirt);                  // white shirt front
		Box(16.1f, 0.f, 270.f, 2.f, 5.2f, 47.f, Tie);                     // black tie
		Box(15.1f, -11.5f, 297.f, 2.4f, 17.f, 10.f, Shirt, FRotator(0.f, 0.f, -24.f)); // collar points
		Box(15.1f, 11.5f, 297.f, 2.4f, 17.f, 10.f, Shirt, FRotator(0.f, 0.f, 24.f));
		Cyl(1.f, 0.f, 322.f, 6.5f, 18.f, Skin);                            // bare neck
		Ball(3.f, 0.f, 353.f, 17.5f, 21.5f, 30.f, Skin);                   // blank pale oval head
		Ball(6.f, 0.f, 346.f, 4.6f, 12.5f, 23.f, Skin);                   // slightly protruding chin / jaw

		Root->SetActorHiddenInGame(true);

		APointLight* Light = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(FVector(0.f, 0.f, -6000.f)), P);
		if (Light)
		{
			if (UPointLightComponent* C = Cast<UPointLightComponent>(Light->GetLightComponent()))
			{
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensityUnits(ELightUnits::Candelas);
				C->SetIntensity(110.f);
				C->SetLightColor(FLinearColor(0.78f, 0.86f, 1.f), false);
				C->SetAttenuationRadius(900.f);
				C->SetSourceRadius(12.f);
				C->SetCastShadows(false);
			}
			Light->SetActorHiddenInGame(true);
			OutLight = Light;
		}
	}
}

void ANWSStoryPlayerController::BuildForestWorld()
{
	UWorld* World = GetWorld();
	if (!World) { return; }

	UStaticMesh* Cube = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = LoadForestObject<UStaticMesh>(TEXT("/Engine/BasicShapes/Cone.Cone"));
	FForestKit Kit{World, Cube, Cylinder, Sphere, Cone};

	UMaterialInterface* MPlaster = LoadForestMaterial(TEXT("M_StoryPlaster"));
	UMaterialInterface* MRoof = LoadForestMaterial(TEXT("M_StoryRoof"));
	UMaterialInterface* MTrim = LoadForestMaterial(TEXT("M_StoryPlasterSage"));
	UMaterialInterface* MWhite = LoadForestMaterial(TEXT("M_StoryWhite"));
	UMaterialInterface* MGlass = LoadForestMaterial(TEXT("M_StoryGlassWindow"));
	UMaterialInterface* MWalnut = LoadForestMaterial(TEXT("M_StoryWalnut"));
	UMaterialInterface* MSidewalk = LoadForestMaterial(TEXT("M_StorySidewalk"));
	UMaterialInterface* MFence = LoadForestMaterial(TEXT("M_StoryForestFence"));

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;

	// A real sky which slowly gives way to a moonlit night.
	World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, P);
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
		FTransform(FRotator(-44.f, 32.f, 0.f), FVector(0.f, 0.f, 3000.f)), P))
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensity(3.6f);
			L->SetLightColor(FLinearColor(1.f, 0.955f, 0.86f), false);
			L->SetAtmosphereSunLight(true);
			L->SetCastShadows(true);
			L->SetForwardShadingPriority(5);
		}
		ForestSun = Sun;
	}
	if (ADirectionalLight* Moon = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
		FTransform(FRotator(-58.f, -142.f, 0.f), FVector(0.f, 0.f, 3100.f)), P))
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Moon->GetLightComponent()))
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensity(0.f);
			L->SetLightColor(FLinearColor(0.53f, 0.68f, 1.f), false);
			L->SetAtmosphereSunLight(false);
			L->SetCastShadows(true);
			L->SetForwardShadingPriority(1);
		}
		ForestMoon = Moon;
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, P))
	{
		if (USkyLightComponent* S = Sky->GetLightComponent())
		{
			S->SetMobility(EComponentMobility::Movable);
			S->SetRealTimeCapture(true);
			S->SetIntensity(0.65f);
			S->SetLowerHemisphereColor(FLinearColor(0.42f, 0.52f, 0.48f, 1.f));
			S->RecaptureSky();
		}
		ForestSkyLight = Sky;
	}
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(),
		FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -30.f)), P))
	{
		if (UExponentialHeightFogComponent* F = Fog->GetComponent())
		{
			F->SetMobility(EComponentMobility::Movable);
			F->SetFogDensity(0.006f);
			F->SetFogHeightFalloff(0.07f);
			F->SetFogMaxOpacity(0.50f);
			F->SetStartDistance(1200.f);
			F->SetFogInscatteringColor(FLinearColor(0.67f, 0.78f, 0.88f, 1.f));
		}
		ForestFog = Fog;
	}
	if (APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, P))
	{
		PP->bUnbound = true;
		PP->Priority = 2.f;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = -2.2f;
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = -2.2f;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.05f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.32f;
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.28f;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.10f;
		ForestPostProcess = PP;
	}

	// A vast, flat forest floor. The mossy ground patches are instanced with the trees.
	if (AStaticMeshActor* Ground = Kit.Make(Cube, LoadForestMaterial(TEXT("M_StoryForestGround")),
		FVector(0.f, 0.f, -10.f), FVector(12000.f, 12000.f, 0.2f), FRotator::ZeroRotator, true, false))
	{
		ForestGroundActor = Ground;
	}

	// ---- Big school and its front gates, seen behind the starting point --------------------
	const float SX = -2300.f;      // centre of the main block; front facade is at x = -1850
	const float Depth = 900.f;
	const float Width = 1500.f;
	const float Height = 660.f;

	// Every fixed school / gate / fence mesh is collected so that all of it can vanish
	// the instant Sarmat steps outside the gate and turns around.
	ForestSchoolActors.Reset();
	Kit.Collector = &ForestSchoolActors;

	// Courtyard walk from the gates to the front steps (the forest itself deliberately has no path).
	Kit.Box(-1080.f, 0.f, 0.6f, 1290.f, 430.f, 3.f, MSidewalk, false, false);
	Kit.Box(-1120.f, 0.f, -0.1f, 1600.f, 980.f, 4.f, MTrim, false, false);
	Kit.Box(SX, 0.f, Height * 0.5f, Depth, Width, Height, MPlaster, true);
	Kit.Box(SX, 0.f, 24.f, Depth + 46.f, Width + 55.f, 48.f, MRoof, false);
	Kit.Box(SX, 0.f, Height - 10.f, Depth + 40.f, Width + 40.f, 28.f, MWhite, false);
	Kit.Box(SX, 0.f, Height + 34.f, Depth + 55.f, Width + 70.f, 54.f, MRoof, false);
	Kit.Box(SX, 0.f, Height + 72.f, Depth - 100.f, Width - 120.f, 34.f, MRoof, false);

	// Central tower with a clock, spire and the sealed front door.
	Kit.Box(-1780.f, 0.f, 385.f, 170.f, 500.f, 770.f, MPlaster, true);
	Kit.Box(-1780.f, 0.f, 782.f, 208.f, 542.f, 38.f, MWhite, false);
	Kit.Box(-1780.f, 0.f, 820.f, 195.f, 525.f, 40.f, MRoof, false);
	Kit.ConeAt(-1780.f, 0.f, 910.f, 195.f, 160.f, MRoof);
	Kit.Cyl(-1688.f, 0.f, 594.f, 63.f, 8.f, MRoof, false, true, FRotator(90.f, 0.f, 0.f));
	Kit.Cyl(-1683.f, 0.f, 594.f, 54.f, 5.f, MWhite, false, true, FRotator(90.f, 0.f, 0.f));
	Kit.Box(-1679.f, 0.f, 596.f, 3.f, 5.f, 40.f, MRoof, false, true);
	Kit.Box(-1679.f, 10.f, 592.f, 3.f, 5.f, 29.f, MRoof, false, true, FRotator(0.f, 0.f, 55.f));
	Kit.Box(-1694.f, 0.f, 122.f, 16.f, 170.f, 244.f, MWalnut, false, true);
	Kit.Box(-1687.f, 0.f, 122.f, 8.f, 132.f, 214.f, MTrim, false, true);
	Kit.Box(-1680.f, 0.f, 126.f, 6.f, 10.f, 190.f, MWhite, false, true);
	Kit.Box(-1685.f, 0.f, 238.f, 12.f, 178.f, 13.f, MWhite, false, true);
	// front steps
	Kit.Box(-1675.f, 0.f, 11.f, 80.f, 500.f, 22.f, MPlaster, true);
	Kit.Box(-1638.f, 0.f, 7.f, 70.f, 580.f, 14.f, MPlaster, true);
	Kit.Box(-1598.f, 0.f, 3.5f, 70.f, 660.f, 7.f, MPlaster, true);

	// Rows of tall school windows with pale frames and dark glass.
	for (int32 Row = 0; Row < 3; ++Row)
	{
		const float Z = 160.f + Row * 172.f;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			for (int32 Col = 0; Col < 4; ++Col)
			{
				const float Y = Side * (312.f + Col * 140.f);
				Kit.Box(-1846.f, Y, Z, 7.f, 106.f, 138.f, MWhite, false, true);
				Kit.Box(-1841.f, Y, Z, 6.f, 88.f, 120.f, MGlass, false, true);
				Kit.Box(-1836.8f, Y, Z, 4.f, 5.f, 120.f, MWhite, false, true);
				Kit.Box(-1836.8f, Y, Z, 4.f, 88.f, 5.f, MWhite, false, true);
			}
		}
	}
	// Side facades: a handful of windows so the huge building reads from every angle.
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		for (int32 Row = 0; Row < 2; ++Row)
		{
			for (int32 Col = 0; Col < 4; ++Col)
			{
				const float X = -2600.f + Col * 205.f;
				const float Z = 230.f + Row * 210.f;
				Kit.Box(X, Side * 749.f, Z, 112.f, 7.f, 138.f, MWhite, false, true);
				Kit.Box(X, Side * 754.f, Z, 94.f, 6.f, 120.f, MGlass, false, true);
				Kit.Box(X, Side * 758.f, Z, 5.f, 4.f, 120.f, MWhite, false, true);
			}
		}
	}
	// A narrow lit window on the tower.
	Kit.Box(-1693.f, 0.f, 388.f, 8.f, 101.f, 146.f, MWhite, false, true);
	Kit.Box(-1688.f, 0.f, 388.f, 7.f, 82.f, 126.f, MGlass, false, true);
	Kit.Box(-1683.f, 0.f, 388.f, 4.f, 5.f, 126.f, MWhite, false, true);

	// Gate posts and the iron gate spanning the road behind the starting point.
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const float PostY = Side * 177.f;
		Kit.Box(ForestGateX, PostY, 145.f, 56.f, 56.f, 290.f, MTrim, true);
		Kit.Box(ForestGateX, PostY, 300.f, 74.f, 74.f, 20.f, MRoof, false);
		Kit.Ball(ForestGateX, PostY, 330.f, 26.f, 26.f, 26.f, MRoof, false);
		for (float Y = Side * 214.f; FMath::Abs(Y) <= 1220.f; Y += 44.f * Side)
		{
			Kit.Box(ForestGateX, Y, 130.f, 5.f, 5.f, 238.f, MFence, false);
			if (FMath::Abs(Y) > 1100.f || FMath::Abs(Y) < 300.f)
			{
				Kit.Box(ForestGateX, Y, 145.f, 16.f, 16.f, 330.f, MFence, true);
				Kit.Box(ForestGateX, Y, 320.f, 26.f, 26.f, 24.f, MRoof, false);
			}
		}
		Kit.Box(ForestGateX, Side * 717.f, 26.f, 8.f, 1010.f, 8.f, MFence, true);
		Kit.Box(ForestGateX, Side * 717.f, 128.f, 7.f, 1010.f, 7.f, MFence, true);
		Kit.Box(ForestGateX, Side * 717.f, 242.f, 10.f, 1010.f, 9.f, MFence, true);
	}
	Kit.Box(ForestGateX, 0.f, 336.f, 16.f, 424.f, 28.f, MFence, false);
	Kit.Box(ForestGateX, 0.f, 376.f, 44.f, 50.f, 58.f, MRoof, false);
	Kit.Ball(ForestGateX, 0.f, 420.f, 18.f, 18.f, 18.f, MWhite, false);
	Kit.Collector = nullptr;

	// ---- Instanced forest geometry --------------------------------------------------------
	ForestInstancesActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (!ForestInstancesActor) { return; }
	USceneComponent* Root = NewObject<USceneComponent>(ForestInstancesActor, TEXT("ForestInstanceRoot"));
	Root->SetMobility(EComponentMobility::Movable);
	ForestInstancesActor->SetRootComponent(Root);
	Root->RegisterComponent();
	ForestInstancesActor->AddInstanceComponent(Root);

	auto MakeISM = [&](UStaticMesh* Mesh, UMaterialInterface* Mat, bool bCollide, bool bShadow) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(ForestInstancesActor, NAME_None, RF_Transient);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(Root);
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
		ForestInstancesActor->AddInstanceComponent(C);
		C->RegisterComponent();
		return C;
	};
	// Invisible narrow trunk colliders; their instances live at the feet of the Fab trees.
	ForestTrunks = MakeISM(Cylinder, LoadForestMaterial(TEXT("M_StoryForestBark")), true, false);
	if (ForestTrunks) { ForestTrunks->SetVisibility(false); }
	// Visible trees: the imported Fab "Mobile Trees Model" (two authored material slots).
	UStaticMesh* FabTreeMesh = LoadForestObject<UStaticMesh>(TEXT("/Game/NWS/Story/FabTrees/SM_FabMobileTree.SM_FabMobileTree"));
	ForestTrees = MakeISM(FabTreeMesh, nullptr, false, true);
	ForestRocks = MakeISM(Sphere, LoadForestMaterial(TEXT("M_StoryForestRock")), false, true);
	ForestGroundPatches = MakeISM(Sphere, LoadForestMaterial(TEXT("M_StoryForestGroundDark")), false, false);

	ForestStaticTextures.Reset();
	for (int32 i = 0; i < 8; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/NWS/Story/Forest/T_ForestStatic%02d.T_ForestStatic%02d"), i, i);
		if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path))
		{
			ForestStaticTextures.Add(Tex);
		}
	}
	if (ForestStaticTextures.Num() == 0)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS FOREST: no static-noise frames were found."));
	}

	AActor* SlenderRoot = nullptr;
	APointLight* SlenderLight = nullptr;
	BuildSlenderMan(World, SlenderRoot, SlenderLight);
	ForestSlenderRoot = SlenderRoot;
	ForestSlenderLight = SlenderLight;
}

void ANWSStoryPlayerController::SpawnForestPawn()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	StoryPawn = World->SpawnActor<ANWSStoryPawn>(ANWSStoryPawn::StaticClass(), ForestStartLocation, FRotator::ZeroRotator, P);
	if (!StoryPawn)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS FOREST: could not spawn the first-person pawn."));
		return;
	}
	StoryPawn->ConfigureForHouse();
	StoryPawn->SetMirrorBodyVisible(false);
	Possess(StoryPawn);
	StoryPawn->SetActorLocation(ForestStartLocation);
	SetControlRotation(FRotator::ZeroRotator);
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Walking);
		Movement->MaxWalkSpeed = ForestWalkSpeed;
		Movement->MaxAcceleration = 1800.f;
		Movement->BrakingDecelerationWalking = 1500.f;
		Movement->JumpZVelocity = 380.f;
		Movement->bOrientRotationToMovement = false;
	}
}

void ANWSStoryPlayerController::BeginForestScene()
{
	bForestMode = true;
	bHouseMode = false;
	bForestEndingShown = false;
	bForestFinaleActive = false;
	bForestDeep = false;
	bForestSchoolGone = false;
	bForestHasLeftGates = false;
	ForestTime = 0.f;
	ForestFinaleElapsed = 0.f;
	ForestFinaleAt = 600.f;
	ForestFinaleDuration = 8.31f;
	ForestTimeScale = 1.f;
	ForestTurnAccum = 0.f;
	ForestLastYaw = 0.f;
	ForestRegenCooldown = 0.f;
	ForestStreamTimer = 0.f;
	ForestLogAccum = 0.f;
	ForestWalkRegenTimer = 0.f;
	HouseCheatBuffer.Reset();
	ForestCheatBuffer.Reset();
	ForestCellX = 1000000;
	ForestCellY = 1000000;
	ForestCellEpochs.Reset();
	ForestActiveCells.Reset();
	bReturningToMenu = false;
	bPauseMenuOpen = false;
	PauseToggleGuard = 0.f;
	bDevForestAuto = FParse::Param(FCommandLine::Get(), TEXT("NWSDevForestAuto"));
	FParse::Value(FCommandLine::Get(), TEXT("NWSDevForestScale="), ForestTimeScale);
	ForestTimeScale = FMath::Clamp(ForestTimeScale, 0.05f, 120.f);

	BuildForestWorld();
	SpawnForestPawn();
	CreateStoryHud();
	ApplyStorySettings();
	if (StoryPawn)
	{
		StoryPawn->SetMirrorBodyVisible(false);
	}
	UpdateForestStreaming(true);
	if (ForestTrunks && ForestGroundActor)
	{
		const FBoxSphereBounds TB = ForestTrunks->GetBounds();
		FVector GroundOrigin, GroundExtent;
		ForestGroundActor->GetActorBounds(true, GroundOrigin, GroundExtent);
		UE_LOG(LogNWS, Log, TEXT("NWS FOREST: debug bounds — trunks=%d fabTrees=%d registered=%d origin=(%.0f,%.0f,%.0f) extent=%.0f; ground origin=(%.0f,%.0f,%.0f) extent=%.0f"),
			ForestTrunks->GetInstanceCount(), ForestTrees ? ForestTrees->GetInstanceCount() : -1, ForestTrunks->IsRegistered() ? 1 : 0,
			TB.Origin.X, TB.Origin.Y, TB.Origin.Z, TB.BoxExtent.Size(),
			GroundOrigin.X, GroundOrigin.Y, GroundOrigin.Z, GroundExtent.Size());
	}
	UpdateForestEnvironment(0.f);
	UpdateForestHudSnapshot();

#if !UE_BUILD_SHIPPING
	// In uncooked editor runs the Slender materials would otherwise compile their shaders only
	// at the climax (visible as a "Preparing Shaders" flash). Trigger that compile now, while
	// the opening black fade covers the screen, and hide the figure again almost immediately.
	if (ForestSlenderRoot)
	{
		const FVector WarmLoc(ForestStartLocation.X + 470.f, ForestStartLocation.Y, 0.f);
		ForestSlenderRoot->SetActorLocationAndRotation(WarmLoc, FRotator(0.f, 180.f, 0.f));
		ForestSlenderRoot->SetActorHiddenInGame(false);
		ForestWarmupTimer = 0.35f;
	}
#endif

	if (WindSound)
	{
		ForestWindAudio = UGameplayStatics::SpawnSound2D(this, WindSound, 0.20f, 0.82f, 0.f, nullptr, false, false);
		if (ForestWindAudio) { ForestWindAudio->bAutoDestroy = false; }
	}
	UE_LOG(LogNWS, Log, TEXT("NWS FOREST: gameplay started at the school gates; goal is 'ИДИ. НАЙДИ ЕГО.'; finale at %.1f s (scale %.2f)."),
		ForestFinaleAt, ForestTimeScale);
}

void ANWSStoryPlayerController::UpdateForestStreaming(bool bForce)
{
	if (!StoryPawn) { return; }
	const FVector P = StoryPawn->GetActorLocation();
	const FIntPoint PC = ForestCellOf(P);
	if (!bForce && PC.X == ForestCellX && PC.Y == ForestCellY) { return; }
	ForestCellX = PC.X;
	ForestCellY = PC.Y;
	TSet<FIntPoint> Desired;
	for (int32 DX = -ForestCellRadius; DX <= ForestCellRadius; ++DX)
	{
		for (int32 DY = -ForestCellRadius; DY <= ForestCellRadius; ++DY)
		{
			const FIntPoint Cell(PC.X + DX, PC.Y + DY);
			Desired.Add(Cell);
			if (!ForestCellEpochs.Contains(Cell)) { ForestCellEpochs.Add(Cell, 0); }
		}
	}
	bool bChanged = false;
	if (ForestActiveCells.Num() != Desired.Num()) { bChanged = true; }
	if (!bChanged)
	{
		for (const FIntPoint& Cell : Desired)
		{
			if (!ForestActiveCells.Contains(Cell)) { bChanged = true; break; }
		}
	}
	ForestActiveCells = MoveTemp(Desired);
	if (bChanged) { RebuildForestInstances(); }
}

void ANWSStoryPlayerController::RebuildForestInstances()
{
	if (!ForestInstancesActor) { return; }
	FForestBatch Batch;
	for (const FIntPoint& Cell : ForestActiveCells)
	{
		AppendForestCell(Cell, ForestCellEpochs.FindRef(Cell), bForestDeep, bForestSchoolGone, Batch);
	}
	auto Feed = [](UInstancedStaticMeshComponent* ISM, const TArray<FTransform>& Transforms)
	{
		if (!ISM) { return; }
		ISM->ClearInstances();
		if (Transforms.Num() > 0) { ISM->AddInstances(Transforms, false, false); }
	};
	Feed(ForestTrunks, Batch.Trunks);
	Feed(ForestTrees, Batch.Trees);
	Feed(ForestRocks, Batch.Rocks);
	Feed(ForestGroundPatches, Batch.GroundPatches);
	UE_LOG(LogNWS, Log, TEXT("NWS FOREST: instanced wood rebuilt — cells=%d fabTrees=%d colliders=%d stones=%d moss=%d"),
		ForestActiveCells.Num(), Batch.Trees.Num(), Batch.Trunks.Num(), Batch.Rocks.Num(), Batch.GroundPatches.Num());
}

void ANWSStoryPlayerController::HideForestSchool()
{
	if (bForestSchoolGone) { return; }
	bForestSchoolGone = true;
	int32 Hidden = 0;
	for (AStaticMeshActor* Actor : ForestSchoolActors)
	{
		if (!Actor) { continue; }
		Actor->SetActorHiddenInGame(true);
		Actor->SetActorEnableCollision(false);
		++Hidden;
	}
	ForestSchoolActors.Reset();
	UE_LOG(LogNWS, Log, TEXT("NWS FOREST: Sarmat stepped outside the gates and turned — the school, gates and fence vanished instantly (%d meshes)."), Hidden);
}

void ANWSStoryPlayerController::RegenerateForestBehind(bool bFromTurn)
{
	if (!StoryPawn) { return; }
	const FVector P = StoryPawn->GetActorLocation();
	const FVector Forward = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector();
	const FVector2D Fwd2(Forward.X, Forward.Y);
	int32 Changed = 0;
	for (const FIntPoint& Cell : ForestActiveCells)
	{
		const FVector2D C = ForestCellCenter(Cell);
		const FVector2D D = C - FVector2D(P.X, P.Y);
		const float Dist = D.Size();
		if (Dist < 420.f) { continue; }
		const float Dot = FVector2D::DotProduct(D / FMath::Max(1.f, Dist), Fwd2);
		if (Dot > -0.25f) { continue; } // at least ~105 degrees behind: outside the player's view
		const int32 OldEpoch = ForestCellEpochs.FindRef(Cell);
		ForestCellEpochs.Add(Cell, OldEpoch + 1);
		++Changed;
	}
	if (Changed > 0)
	{
		RebuildForestInstances();
		if (bFromTurn)
		{
			UE_LOG(LogNWS, Log, TEXT("NWS FOREST: Sarmat turned; the wood changed behind his back (%d cells)."), Changed);
		}
	}
}

void ANWSStoryPlayerController::UpdateForestEnvironment(float DeltaSeconds)
{
	const float T = FMath::Clamp(ForestTime / ForestFinaleAt, 0.f, 1.f);
	const float Dusk = ForestSmooth(0.08f, 0.99f, T);
	if (ForestSun)
	{
		const FRotator Rot(FMath::Lerp(-44.f, 8.f, Dusk), FMath::Lerp(32.f, -28.f, Dusk), 0.f);
		ForestSun->SetActorRotation(Rot);
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(ForestSun->GetLightComponent()))
		{
			const FLinearColor DayC(1.f, 0.955f, 0.86f);
			const FLinearColor DuskC(1.f, 0.48f, 0.24f);
			const FLinearColor NightC(0.42f, 0.53f, 0.80f);
			const FLinearColor Col = Dusk < 0.70f
				? FMath::Lerp(DayC, DuskC, FMath::Clamp(Dusk / 0.70f, 0.f, 1.f))
				: FMath::Lerp(DuskC, NightC, FMath::Clamp((Dusk - 0.70f) / 0.30f, 0.f, 1.f));
			L->SetLightColor(Col, false);
			L->SetIntensity(FMath::Lerp(3.6f, 0.015f, Dusk));
		}
	}
	if (ForestMoon)
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(ForestMoon->GetLightComponent()))
		{
			L->SetIntensity(FMath::Lerp(0.f, 1.2f, ForestSmooth(0.38f, 0.96f, T)));
		}
	}
	if (ForestSkyLight)
	{
		if (USkyLightComponent* S = ForestSkyLight->GetLightComponent())
		{
			S->SetIntensity(FMath::Lerp(0.65f, 0.35f, Dusk));
			const FLinearColor Low = FMath::Lerp(FLinearColor(0.42f, 0.52f, 0.48f), FLinearColor(0.045f, 0.065f, 0.12f), Dusk);
			S->SetLowerHemisphereColor(Low);
		}
	}
	if (ForestFog)
	{
		if (UExponentialHeightFogComponent* F = ForestFog->GetComponent())
		{
			const FLinearColor DayFog(0.67f, 0.78f, 0.88f);
			const FLinearColor DuskFog(0.64f, 0.46f, 0.35f);
			const FLinearColor NightFog(0.022f, 0.032f, 0.070f);
			const FLinearColor FogC = Dusk < 0.68f
				? FMath::Lerp(DayFog, DuskFog, FMath::Clamp(Dusk / 0.68f, 0.f, 1.f))
				: FMath::Lerp(DuskFog, NightFog, FMath::Clamp((Dusk - 0.68f) / 0.32f, 0.f, 1.f));
			F->SetFogDensity(FMath::Lerp(0.006f, 0.016f, Dusk));
			F->SetFogMaxOpacity(FMath::Lerp(0.50f, 0.72f, Dusk));
			F->SetStartDistance(FMath::Lerp(1200.f, 300.f, Dusk));
			F->SetFogInscatteringColor(FogC);
		}
	}
	if (ForestPostProcess)
	{
		FPostProcessSettings& S = ForestPostProcess->Settings;
		S.AutoExposureBias = FMath::Lerp(0.05f, -0.9f, Dusk);
		S.VignetteIntensity = FMath::Lerp(0.32f, 0.50f, Dusk);
	}
}

void ANWSStoryPlayerController::UpdateForestHudSnapshot()
{
	FStoryHudSnapshot Next;
	Next.bHouseMode = true;
	Next.bForestMode = true;
	if (bForestEndingShown)
	{
		Next.bEnding = true;
		Next.EndingAlpha = FMath::Clamp((ForestTime - ForestEndingStartedAt) / 0.95f, 0.f, 1.f);
		Next.FadeAlpha = 0.f;
		HudSnapshot = Next;
		return;
	}
	if (bForestFinaleActive)
	{
		Next.FadeAlpha = 0.f;
		Next.CrosshairAlpha = 0.f;
		Next.ObjectiveAlpha = 0.f;
		Next.ForestStaticAlpha = FMath::Clamp(ForestFinaleElapsed / ForestRevealRampSeconds, 0.f, 1.f);
		if (ForestStaticTextures.Num() > 0)
		{
			const int32 Frame = (FMath::FloorToInt(ForestFinaleElapsed * 29.97f) * 5 + FMath::FloorToInt(ForestFinaleElapsed * 7.3f)) % ForestStaticTextures.Num();
			Next.ForestStaticTexture = ForestStaticTextures.IsValidIndex(Frame) ? ForestStaticTextures[Frame].Get() : nullptr;
		}
		HudSnapshot = Next;
		return;
	}
	Next.FadeAlpha = 1.f - ForestSmooth(0.f, 1.8f, ForestTime);
	Next.CrosshairAlpha = FMath::Clamp((ForestTime - 1.0f) / 0.8f, 0.f, 1.f);
	Next.ObjectiveAlpha = FMath::Clamp((ForestTime - 0.4f) / 0.8f, 0.f, 1.f);
	Next.ObjectiveMain = FString(TEXT("ИДИ. НАЙДИ ЕГО."));
	HudSnapshot = Next;
}

FVector ANWSStoryPlayerController::ChooseForestRevealPoint() const
{
	if (!StoryPawn) { return FVector(0.f, 0.f, 0.f); }
	const FVector P = StoryPawn->GetActorLocation();
	const float Yaw = GetControlRotation().Yaw;
	const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Right = FRotator(0.f, Yaw + 90.f, 0.f).Vector();
	FForestBatch All;
	for (const FIntPoint& Cell : ForestActiveCells)
	{
		AppendForestCell(Cell, ForestCellEpochs.FindRef(Cell), bForestDeep, bForestSchoolGone, All);
	}
	const FVector2D A(P.X, P.Y);
	auto IsClear = [&](const FVector2D& Target2)
	{
		const float RealX = Target2.X, RealY = Target2.Y;
		if (!bForestSchoolGone && RealX > -2900.f && RealX < -1620.f && FMath::Abs(RealY) < 900.f) { return false; }
		auto Inspect = [&](const TArray<FTransform>& Trunks)
		{
			for (const FTransform& T : Trunks)
			{
				const FVector L = T.GetLocation();
				const float Rad = T.GetScale3D().X * 50.f;
				const FVector2D C(L.X, L.Y);
				if (FVector2D::Distance(C, Target2) < Rad + 105.f) { return false; }
				if (ForestDistanceToSegment(C, A, Target2) < Rad + 58.f) { return false; }
			}
			return true;
		};
		return Inspect(All.Trunks);
	};
	const float Distances[] = { 470.f, 430.f, 390.f, 510.f, 350.f, 550.f };
	const float Laterals[] = { 0.f, 55.f, -55.f, 110.f, -110.f, 170.f, -170.f };
	for (float Dist : Distances)
	{
		for (float Lat : Laterals)
		{
			const FVector2D Target2(P.X + Fwd.X * Dist + Right.X * Lat, P.Y + Fwd.Y * Dist + Right.Y * Lat);
			if (IsClear(Target2)) { return FVector(Target2.X, Target2.Y, 0.f); }
		}
	}
	return FVector(P.X + Fwd.X * 400.f + Right.X * 55.f, P.Y + Fwd.Y * 400.f + Right.Y * 55.f, 0.f);
}

void ANWSStoryPlayerController::TriggerForestFinale()
{
	if (bForestFinaleActive || bForestEndingShown) { return; }
	bForestFinaleActive = true;
	ForestFinaleElapsed = 0.f;

	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Target = ChooseForestRevealPoint();
	const float FaceYaw = (CamLoc - Target).Rotation().Yaw;
	if (ForestSlenderRoot)
	{
		ForestSlenderRoot->SetActorRotation(FRotator(0.f, FaceYaw, 0.f));
		ForestSlenderRoot->SetActorLocation(Target);
		ForestSlenderRoot->SetActorHiddenInGame(false);
	}
	if (ForestSlenderLight)
	{
		// A cold light from beside the viewer: it carves the dark suit out of the night without
		// blowing out the pale head and shirt, which also carry a faint self-illumination.
		const FVector FlatFwd = FRotator(0.f, CamRot.Yaw, 0.f).Vector();
		const FVector FlatRight = FRotator(0.f, CamRot.Yaw + 90.f, 0.f).Vector();
		ForestSlenderLight->SetActorLocation(CamLoc + FlatFwd * 30.f + FlatRight * 32.f + FVector(0.f, 0.f, 14.f));
		ForestSlenderLight->SetActorHiddenInGame(false);
	}
	if (StoryPawn)
	{
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	if (SlenderStaticSound)
	{
		SlenderStaticAudio = UGameplayStatics::SpawnSound2D(this, SlenderStaticSound, 0.78f, 1.f, 0.f, nullptr, false, false);
		if (SlenderStaticAudio) { SlenderStaticAudio->bAutoDestroy = false; }
		ForestFinaleDuration = FMath::Max(ForestRevealRampSeconds, SlenderStaticSound->GetDuration());
	}
	else
	{
		ForestFinaleDuration = 8.31f;
	}
	if (ForestWindAudio)
	{
		ForestWindAudio->FadeOut(0.30f, 0.f);
		ForestWindAudio = nullptr;
	}
	UE_LOG(LogNWS, Log, TEXT("NWS FOREST: ten-minute timer finished at %.3f s; Slender Man appeared at (%.0f, %.0f); static sound=%.3f s; ramp=5.0 s."),
		ForestTime, Target.X, Target.Y, ForestFinaleDuration);
	UE_LOG(LogNWS, Log, TEXT("NWS AUDIO: forest wind stopped; supplied Slender static started (playing=%d)."), SlenderStaticAudio ? 1 : 0);
}

void ANWSStoryPlayerController::FinishForestFinale()
{
	if (SlenderStaticAudio)
	{
		SlenderStaticAudio->Stop();
		SlenderStaticAudio->DestroyComponent();
		SlenderStaticAudio = nullptr;
	}
	if (ForestSlenderRoot) { ForestSlenderRoot->SetActorHiddenInGame(true); }
	if (ForestSlenderLight) { ForestSlenderLight->SetActorHiddenInGame(true); }
	bForestFinaleActive = false;
	bForestEndingShown = true;
	ForestEndingStartedAt = ForestTime;
	UpdateForestHudSnapshot();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: Slender static finished; chapter ending card shown (КОНЕЦ ПЕРВОЙ ГЛАВЫ...)."));
}

void ANWSStoryPlayerController::LogForestDevState(float DeltaSeconds)
{
	if (!bDevForestAuto) { return; }
	ForestLogAccum += DeltaSeconds;
	if (ForestLogAccum < 0.35f) { return; }
	ForestLogAccum = 0.f;
	if (StoryPawn)
	{
		const FVector P = StoryPawn->GetActorLocation();
		const FRotator R = GetControlRotation();
		UE_LOG(LogNWS, Log, TEXT("NWS FOREST DEV: time=%.2f x=%.0f y=%.0f z=%.0f yaw=%.1f pitch=%.1f deep=%d outside=%d gone=%d cells=%d finale=%d elapsed=%.2f ending=%d"),
			ForestTime, P.X, P.Y, P.Z, R.Yaw, R.Pitch, bForestDeep ? 1 : 0, bForestHasLeftGates ? 1 : 0, bForestSchoolGone ? 1 : 0, ForestActiveCells.Num(),
			bForestFinaleActive ? 1 : 0, ForestFinaleElapsed, bForestEndingShown ? 1 : 0);
	}
}

void ANWSStoryPlayerController::TickForest(float DeltaSeconds)
{
	if (bReturningToMenu || !StoryPawn || !StoryHudWidget.IsValid()) { return; }
	ForestTime += DeltaSeconds * ForestTimeScale;
	LogForestDevState(DeltaSeconds);

#if !UE_BUILD_SHIPPING
	if (ForestWarmupTimer > 0.f)
	{
		ForestWarmupTimer -= DeltaSeconds;
		if (ForestWarmupTimer <= 0.f && !bForestFinaleActive && !bForestEndingShown && ForestSlenderRoot)
		{
			ForestSlenderRoot->SetActorHiddenInGame(true);
			ForestWarmupTimer = 0.f;
		}
	}
#endif

	if (bForestEndingShown)
	{
		if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			ReturnToMainMenu();
			return;
		}
		UpdateForestHudSnapshot();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	if (bForestFinaleActive)
	{
		ForestFinaleElapsed += DeltaSeconds;
		if (ForestFinaleElapsed >= ForestFinaleDuration)
		{
			FinishForestFinale();
		}
		else
		{
			UpdateForestHudSnapshot();
		}
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	// Developer cheat: typing "skip" drops the forest clock straight to 09:55,
	// leaving exactly five seconds of night before the Slender reveal.
	if (WasInputKeyJustPressed(EKeys::S)) { ForestCheatBuffer.AppendChar(TEXT('s')); }
	if (WasInputKeyJustPressed(EKeys::K)) { ForestCheatBuffer.AppendChar(TEXT('k')); }
	if (WasInputKeyJustPressed(EKeys::I)) { ForestCheatBuffer.AppendChar(TEXT('i')); }
	if (WasInputKeyJustPressed(EKeys::P)) { ForestCheatBuffer.AppendChar(TEXT('p')); }
	if (ForestCheatBuffer.Len() > 8) { ForestCheatBuffer.RightChopInline(ForestCheatBuffer.Len() - 8); }
	if (ForestCheatBuffer.EndsWith(TEXT("skip")))
	{
		ForestCheatBuffer.Reset();
		ForestTime = ForestFinaleAt - 5.f; // 595.0 seconds = 09:55, five seconds before 10:00
		UpdateForestEnvironment(0.f);
		UE_LOG(LogNWS, Log, TEXT("NWS CHEAT: forest code 'skip' accepted — clock jumped to 09:55 (%.2f s); finale in 5.0 game seconds."), ForestTime);
	}

	if (ForestTime >= ForestFinaleAt)
	{
		TriggerForestFinale();
		UpdateForestHudSnapshot();
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	const float PawnX = StoryPawn->GetActorLocation().X;
	if (PawnX > ForestDeepX) { bForestDeep = true; }
	if (PawnX >= ForestLeaveGatesX) { bForestHasLeftGates = true; }
	UpdateForestEnvironment(DeltaSeconds);

	// Look and move. The forest itself is the only obstacle; there are no paths, markers or compasses.
	float MX = 0.f, MY = 0.f;
	GetInputMouseDelta(MX, MY);
	FRotator R = GetControlRotation();
	R.Yaw += MX * ForestMouseSens * MouseSensitivityScale;
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + MY * ForestMouseSens * MouseSensitivityScale, -72.f, 72.f);
	R.Roll = 0.f;
	SetControlRotation(R);
	const float YawDelta = FRotator::NormalizeAxis(R.Yaw - ForestLastYaw);
	ForestLastYaw = R.Yaw;
	ForestRegenCooldown = FMath::Max(0.f, ForestRegenCooldown - DeltaSeconds);
	if (ForestRegenCooldown <= 0.f)
	{
		ForestTurnAccum += FMath::Abs(FMath::DegreesToRadians(YawDelta));
		if (ForestTurnAccum >= FMath::DegreesToRadians(16.f))
		{
			ForestTurnAccum = 0.f;
			ForestRegenCooldown = 0.09f;
			if (bForestHasLeftGates && !bForestSchoolGone)
			{
				// As soon as he is outside the gates and starts any real turn, the school
				// (with gates, fence and courtyard) is simply gone. The wood instantly grows
				// over the place where it stood, as long as it is behind his back.
				HideForestSchool();
			}
			RegenerateForestBehind(true);
		}
	}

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
	if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift))
	{
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement()) { Movement->MaxWalkSpeed = ForestRunSpeed; }
	}
	else
	{
		if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement()) { Movement->MaxWalkSpeed = ForestWalkSpeed; }
	}
	if (WasInputKeyJustPressed(EKeys::SpaceBar)) { StoryPawn->Jump(); }

	// While Sarmat is actually walking, the wood behind him keeps reshuffling every
	// fraction of a second — so when he turns around, the way back is already different.
	if (StoryPawn->GetVelocity().Size2D() > 25.f)
	{
		ForestWalkRegenTimer += DeltaSeconds;
		if (ForestWalkRegenTimer >= 0.24f)
		{
			ForestWalkRegenTimer = 0.f;
			RegenerateForestBehind(false);
		}
	}
	else
	{
		ForestWalkRegenTimer = FMath::Min(ForestWalkRegenTimer, 0.18f);
	}

	ForestStreamTimer += DeltaSeconds;
	if (ForestStreamTimer >= 0.18f)
	{
		ForestStreamTimer = 0.f;
		UpdateForestStreaming(false);
	}

	UpdateForestHudSnapshot();
	StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
}
