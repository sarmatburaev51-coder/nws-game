#include "NWSStoryPlayerController.h"

#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/PointLight.h"
#include "Engine/Scene.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NWS.h"
#include "NWSStoryPawn.h"
#include "SNWSStoryPause.h"
#include "SNWSStoryHud.h"
#include "Framework/Application/SlateApplication.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* StoryMapPath = TEXT("/Game/NWS/Maps/L_StoryChapter1");
	const TCHAR* StoryHouseMapPath = TEXT("/Game/NWS/Maps/L_StoryHouse");
	const TCHAR* StoryMenuMapPath = TEXT("/Game/NWS/Maps/L_MainMenu");
	const float StoryStartX = 120.f;
	const float StoryKnifeX = 420.f;
	const float StoryKnifeY = 28.f;
	const float StoryVictimX = 2200.f;
	const float StoryBarrierX = 2050.f;
	const float StoryPlayableFootZ = 0.f;
	const float StoryKillRange = 295.f;
	const float StoryStabImpactTime = 2.416667f;
	const float StoryStabFadeStartTime = 3.02f;
	const float StoryStabBlackTime = 3.50f;
	const float StoryHouseLoadTime = 6.50f;
	const float StoryOpeningFadeSeconds = 3.0f;
	const float StoryControlDelay = 1.3f;
	const float MouseSensitivity = 0.24f;

	float StorySmooth(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(B - A, 0.0001f), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	AStaticMeshActor* SpawnStoryMesh(
		UWorld* World,
		UStaticMesh* Mesh,
		UMaterialInterface* Material,
		const FVector& Location,
		const FVector& Scale,
		const FRotator& Rotation,
		bool bCollision,
		bool bCastShadow = true)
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
		Component->SetCastShadow(bCastShadow);
		if (bCollision)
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

	AStaticMeshActor* SpawnStoryBox(
		UWorld* World, UStaticMesh* Cube, UMaterialInterface* Material,
		const FVector& Center, const FVector& SizeCm, bool bCollision)
	{
		return SpawnStoryMesh(World, Cube, Material, Center, SizeCm / 100.f, FRotator::ZeroRotator, bCollision, true);
	}

	AStaticMeshActor* SpawnStoryCloud(
		UWorld* World, UStaticMesh* Sphere, UMaterialInterface* Material,
		const FVector& Center, const FVector& RadiiCm)
	{
		return SpawnStoryMesh(World, Sphere, Material, Center, RadiiCm * 2.f / 100.f,
			FRotator::ZeroRotator, false, false);
	}
}

ANWSStoryPlayerController::ANWSStoryPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShouldPerformFullTickWhenPaused = true;

	static ConstructorHelpers::FObjectFinder<USoundBase> WindFinder(TEXT("/Game/NWS/Story/SW_StoryWind.SW_StoryWind"));
	if (WindFinder.Succeeded()) { WindSound = WindFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> TensionFinder(TEXT("/Game/NWS/Story/SW_StoryTension.SW_StoryTension"));
	if (TensionFinder.Succeeded()) { TensionSound = TensionFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> KillMusicFinder(TEXT("/Game/NWS/Story/SW_StoryKillMusic.SW_StoryKillMusic"));
	if (KillMusicFinder.Succeeded()) { KillMusicSound = KillMusicFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> StabFinder(TEXT("/Game/NWS/Story/SW_StoryStab.SW_StoryStab"));
	if (StabFinder.Succeeded()) { StabSound = StabFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> PantFinder(TEXT("/Game/NWS/Story/SW_StoryPant.SW_StoryPant"));
	if (PantFinder.Succeeded()) { PantSound = PantFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> HouseThemeFinder(TEXT("/Game/NWS/Story/SW_StoryHouseTheme.SW_StoryHouseTheme"));
	if (HouseThemeFinder.Succeeded()) { HouseThemeSound = HouseThemeFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> HouseThemeDistortFinder(TEXT("/Game/NWS/Story/SW_StoryHouseThemeDistort.SW_StoryHouseThemeDistort"));
	if (HouseThemeDistortFinder.Succeeded()) { HouseThemeDistortedSound = HouseThemeDistortFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> SchoolPianoFinder(TEXT("/Game/NWS/Story/SW_StorySchoolPiano.SW_StorySchoolPiano"));
	if (SchoolPianoFinder.Succeeded()) { SchoolPianoSound = SchoolPianoFinder.Object; }
	static ConstructorHelpers::FObjectFinder<USoundBase> SlenderStaticFinder(TEXT("/Game/NWS/Story/SW_ForestSlenderStatic.SW_ForestSlenderStatic"));
	if (SlenderStaticFinder.Succeeded()) { SlenderStaticSound = SlenderStaticFinder.Object; }
}

void ANWSStoryPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	LoadStorySettings();

	bShowMouseCursor = false;
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bDevAutoStory = FParse::Param(FCommandLine::Get(), TEXT("NWSDevStoryAuto"));
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (LevelName == TEXT("L_StoryHouse"))
	{
		BeginHouseScene();
		return;
	}
	if (LevelName == TEXT("L_StoryForest"))
	{
		BeginForestScene();
		return;
	}
	if (LevelName == TEXT("L_StoryPark"))
	{
		BeginParkScene();
		return;
	}

	BuildStoryWorld();
	SpawnStoryPawn();
	CreateStoryHud();
	ApplyStorySettings();

	if (WindSound)
	{
		WindAudio = UGameplayStatics::SpawnSound2D(this, WindSound, 0.24f, 1.f, 0.f, nullptr, false, false);
	}
	StoryTime = 0.f;
	DreamSkipHold = 0.f;
	UpdateHudSnapshot();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: Chapter I scene ready."));
}

void ANWSStoryPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PauseMenuWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenuWidget.ToSharedRef());
	}
	PauseMenuWidget.Reset();
	if (bPauseMenuOpen)
	{
		bPauseMenuOpen = false;
		UGameplayStatics::SetGamePaused(this, false);
	}
	if (StoryHudWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(StoryHudWidget.ToSharedRef());
		StoryHudWidget.Reset();
	}
	StopStoryAudio();
	Super::EndPlay(EndPlayReason);
}

void ANWSStoryPlayerController::StopStoryAudio()
{
	for (UAudioComponent* Audio : { WindAudio.Get(), TensionAudio.Get(), KillMusicAudio.Get(), PantAudio.Get(), HouseThemeAudio.Get(),
		HouseThemeDistortedAudio.Get(), SchoolPianoAudio.Get(), SlenderStaticAudio.Get(), ForestWindAudio.Get(),
		ParkMusicAudio.Get(), ParkWindAudio.Get() })
	{
		if (Audio)
		{
			Audio->Stop();
			Audio->DestroyComponent();
		}
	}
	WindAudio = nullptr;
	TensionAudio = nullptr;
	KillMusicAudio = nullptr;
	PantAudio = nullptr;
	HouseThemeAudio = nullptr;
	HouseThemeDistortedAudio = nullptr;
	SchoolPianoAudio = nullptr;
	SlenderStaticAudio = nullptr;
	ForestWindAudio = nullptr;
	ParkMusicAudio = nullptr;
	ParkWindAudio = nullptr;
}

void ANWSStoryPlayerController::BuildStoryWorld()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	USkeletalMesh* VictimMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/NWS/Characters/Sarmat/SK_Sarmat.SK_Sarmat"));
	UAnimSequence* VictimIdle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/NWS/Characters/Sarmat/AS_Sarmat_Idle.AS_Sarmat_Idle"));
	UStaticMesh* KnifeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/NWS/Characters/Sarmat/SM_KitchenKnife.SM_KitchenKnife"));
	UMaterialInterface* WhiteMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Story/M_StoryWhite.M_StoryWhite"));
	UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Story/M_StoryCloud.M_StoryCloud"));
	UMaterialInterface* MistMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Story/M_StoryMist.M_StoryMist"));
	if (!Cube || !Sphere || !VictimMesh || !VictimIdle || !KnifeMesh || !WhiteMat || !CloudMat)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS STORY: one or more story scene assets are missing."));
		return;
	}

	// The long white platform, ten metres above a soft sea of cloud.
	SpawnStoryBox(World, Cube, WhiteMat, FVector(1275.f, 0.f, -14.f), FVector(2870.f, 380.f, 28.f), true);
	// A very subtle lip along each side makes the edge read clearly against the sky.
	SpawnStoryBox(World, Cube, WhiteMat, FVector(1275.f, -188.f, 2.f), FVector(2870.f, 6.f, 4.f), false);
	SpawnStoryBox(World, Cube, WhiteMat, FVector(1275.f, 188.f, 2.f), FVector(2870.f, 6.f, 4.f), false);

	const FVector CloudData[][2] = {
		{FVector(-100.f, -520.f, -290.f), FVector(520.f, 320.f, 150.f)},
		{FVector(430.f, -600.f, -330.f), FVector(610.f, 370.f, 175.f)},
		{FVector(1010.f, -580.f, -340.f), FVector(650.f, 400.f, 180.f)},
		{FVector(1640.f, -610.f, -360.f), FVector(680.f, 420.f, 180.f)},
		{FVector(2280.f, -580.f, -320.f), FVector(640.f, 390.f, 170.f)},
		{FVector(2810.f, -540.f, -300.f), FVector(560.f, 340.f, 150.f)},
		{FVector(-100.f, 540.f, -320.f), FVector(560.f, 350.f, 155.f)},
		{FVector(520.f, 620.f, -360.f), FVector(650.f, 390.f, 175.f)},
		{FVector(1220.f, 590.f, -360.f), FVector(700.f, 420.f, 190.f)},
		{FVector(1900.f, 620.f, -340.f), FVector(680.f, 400.f, 170.f)},
		{FVector(2550.f, 600.f, -330.f), FVector(640.f, 390.f, 160.f)},
		{FVector(3010.f, 560.f, -320.f), FVector(520.f, 340.f, 150.f)},
		{FVector(1220.f, 0.f, -540.f), FVector(1150.f, 530.f, 170.f)},
		{FVector(-620.f, 0.f, -440.f), FVector(480.f, 420.f, 175.f)},
		{FVector(3460.f, 0.f, -310.f), FVector(520.f, 500.f, 200.f)},
		{FVector(1200.f, 1350.f, -520.f), FVector(980.f, 650.f, 260.f)},
		{FVector(1500.f, -1400.f, -560.f), FVector(1000.f, 670.f, 280.f)},
		{FVector(4200.f, 320.f, -260.f), FVector(760.f, 480.f, 250.f)},
		{FVector(4400.f, -420.f, -290.f), FVector(820.f, 510.f, 270.f)},
	};
	for (const auto& Pair : CloudData)
	{
		SpawnStoryCloud(World, Sphere, CloudMat, Pair[0], Pair[1]);
	}
	// A few distant high wisps.
	if (MistMat)
	{
		SpawnStoryCloud(World, Sphere, MistMat, FVector(3600.f, 1100.f, 500.f), FVector(900.f, 260.f, 90.f));
		SpawnStoryCloud(World, Sphere, MistMat, FVector(3800.f, -1000.f, 430.f), FVector(1100.f, 320.f, 100.f));
		SpawnStoryCloud(World, Sphere, MistMat, FVector(1200.f, 1700.f, 260.f), FVector(1250.f, 360.f, 100.f));
	}

	// The quiet person at the far end is the rigged Sarmat character (a natural
	// body silhouette, back to the player), breathing in the ordinary idle loop.
	{
		FActorSpawnParameters VictimParams;
		VictimParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		VictimParams.ObjectFlags |= RF_Transient;
		ASkeletalMeshActor* Victim = World->SpawnActor<ASkeletalMeshActor>(
			ASkeletalMeshActor::StaticClass(),
			FTransform(FRotator(0.f, -90.f, 0.f), FVector(StoryVictimX, 0.f, 0.f)), VictimParams);
		if (Victim)
		{
			if (USkeletalMeshComponent* VictimComponent = Victim->GetSkeletalMeshComponent())
			{
				VictimComponent->SetMobility(EComponentMobility::Movable);
				VictimComponent->SetSkeletalMesh(VictimMesh);
				VictimComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				VictimComponent->SetCastShadow(true);
				VictimComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				VictimComponent->PlayAnimation(VictimIdle, true);
			}
			VictimActor = Victim;
		}
	}

	// The kitchen knife lying on the white floor, slightly turned.
	KnifeActor = SpawnStoryMesh(World, KnifeMesh, nullptr,
		FVector(StoryKnifeX, StoryKnifeY, 1.8f),
		FVector(1.f, 1.f, 1.f), FRotator(0.f, 36.f, 90.f), false, true);

	// Clear, bright high-altitude daylight.
	FActorSpawnParameters ActorParams;
	ActorParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ActorParams.ObjectFlags |= RF_Transient;
	World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FTransform::Identity, ActorParams);

	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
		ADirectionalLight::StaticClass(), FTransform(FRotator(-31.f, 24.f, 0.f), FVector(0.f, 0.f, 2000.f)), ActorParams))
	{
		if (UDirectionalLightComponent* Light = Sun->FindComponentByClass<UDirectionalLightComponent>())
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensity(5.5f);
			Light->SetLightColor(FLinearColor(1.f, 0.965f, 0.90f), false);
			Light->SetAtmosphereSunLight(true);
			Light->SetCastShadows(true);
		}
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform::Identity, ActorParams))
	{
		if (USkyLightComponent* SkyComp = Sky->GetLightComponent())
		{
			SkyComp->SetMobility(EComponentMobility::Movable);
			SkyComp->SetRealTimeCapture(true);
			SkyComp->SetIntensity(0.95f);
			SkyComp->SetLowerHemisphereColor(FLinearColor(0.68f, 0.78f, 0.93f, 1.f));
			SkyComp->RecaptureSky();
		}
	}
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
		AExponentialHeightFog::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -30.f)), ActorParams))
	{
		if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
		{
			FogComp->SetMobility(EComponentMobility::Movable);
			FogComp->SetFogDensity(0.008f);
			FogComp->SetFogHeightFalloff(0.12f);
			FogComp->SetFogMaxOpacity(0.55f);
			FogComp->SetStartDistance(1500.f);
			FogComp->SetFogInscatteringColor(FLinearColor(0.65f, 0.77f, 0.95f, 1.f));
		}
	}
	if (APostProcessVolume* PostProcess = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(), FTransform::Identity, ActorParams))
	{
		PostProcess->bUnbound = true;
		PostProcess->Priority = 1.f;
		FPostProcessSettings& Settings = PostProcess->Settings;
		Settings.bOverride_VignetteIntensity = true;
		Settings.VignetteIntensity = 0.22f;
		Settings.bOverride_BloomIntensity = true;
		Settings.BloomIntensity = 0.55f;
		Settings.bOverride_AutoExposureBias = true;
		Settings.AutoExposureBias = -0.05f;
		Settings.bOverride_FilmGrainIntensity = true;
		Settings.FilmGrainIntensity = 0.10f;
	}
}

void ANWSStoryPlayerController::SpawnStoryPawn()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	StoryPawn = World->SpawnActor<ANWSStoryPawn>(
		ANWSStoryPawn::StaticClass(), FVector(StoryStartX, 0.f, 92.f), FRotator::ZeroRotator, Parameters);
	if (!StoryPawn)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS STORY: could not spawn first-person pawn."));
		return;
	}
	Possess(StoryPawn);
	StoryPawn->SetActorRotation(FRotator(0.f, 0.f, 0.f));
	SetControlRotation(FRotator(-22.f, 0.f, 0.f));
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -72.f;
		PlayerCameraManager->ViewPitchMax = 66.f;
	}
}

void ANWSStoryPlayerController::CreateStoryHud()
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	TSharedRef<SNWSStoryHud> Hud = SNew(SNWSStoryHud).Controller(this);
	StoryHudWidget = Hud;
	GEngine->GameViewport->AddViewportWidgetContent(Hud, 60);
}

void ANWSStoryPlayerController::PickUpKnife()
{
	if (bHasKnife || bStabStarted || bHouseTransitionRequested)
	{
		return;
	}
	bHasKnife = true;
	if (KnifeActor)
	{
		KnifeActor->SetActorHiddenInGame(true);
	}
	if (StoryPawn)
	{
		// The hand is removed from the cutscene; the knife is only revealed
		// when the stab animation itself begins.
		StoryPawn->SetHoldingKnife(false);
	}
	if (TensionSound)
	{
		TensionAudio = UGameplayStatics::SpawnSound2D(this, TensionSound, 0.30f, 1.f, 0.f, nullptr, false, false);
		if (TensionAudio)
		{
			TensionAudio->FadeIn(1.6f, 0.36f);
		}
	}
	if (WindAudio)
	{
		WindAudio->AdjustVolume(1.2f, 0.12f);
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: kitchen knife picked up. Slow approach begins."));
}

void ANWSStoryPlayerController::BeginStab()
{
	if (!bHasKnife || bStabStarted || bHouseTransitionRequested || !StoryPawn)
	{
		return;
	}
	bStabStarted = true;
	StabElapsed = 0.f;
	bImpactTriggered = false;
	AimTarget = EStoryAimTarget::None;
	if (UCharacterMovementComponent* Movement = StoryPawn->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->MaxWalkSpeed = 0.f;
	}
	StoryPawn->SetHoldingKnife(true);
	StoryPawn->PlayKnifeStab();
	if (TensionAudio)
	{
		TensionAudio->FadeOut(0.30f, 0.f);
	}
	if (WindAudio)
	{
		WindAudio->FadeOut(1.50f, 0.f);
	}
	if (KillMusicSound)
	{
		KillMusicAudio = UGameplayStatics::SpawnSound2D(this, KillMusicSound, 0.95f, 1.f, 0.f, nullptr, false, false);
	}
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: knife stab started."));
}

void ANWSStoryPlayerController::OpenHouseScene()
{
	if (bHouseTransitionRequested)
	{
		return;
	}
	bHouseTransitionRequested = true;
	AimTarget = EStoryAimTarget::None;
	StopStoryAudio();
	UE_LOG(LogNWS, Log, TEXT("NWS STORY: blackout complete; opening L_StoryHouse."));
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/NWS/Maps/L_StoryHouse")), true,
		TEXT("game=/Script/NWS.NWSStoryGameMode"));
}

void ANWSStoryPlayerController::ReturnToMainMenu()
{
	if (bReturningToMenu)
	{
		return;
	}
	bReturningToMenu = true;
	StopStoryAudio();
	UGameplayStatics::OpenLevel(this, FName(StoryMenuMapPath));
}

void ANWSStoryPlayerController::UpdateDevAutoStory(float DeltaSeconds)
{
	if (!StoryPawn || !VictimActor || !KnifeActor || bHouseTransitionRequested)
	{
		return;
	}
	FVector CamLoc;
	FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	const FVector VictimAim = VictimActor->GetActorLocation() + FVector(0.f, 0.f, 112.f);

	if (!bHasKnife)
	{
		if (StoryTime > 12.0f)
		{
			const FVector KnifeAim = KnifeActor->GetComponentsBoundingBox(true).GetCenter();
			SetControlRotation((KnifeAim - CamLoc).Rotation());
			if (AimTarget == EStoryAimTarget::Knife)
			{
				DevAutoWait += DeltaSeconds;
				if (DevAutoWait > 0.8f)
				{
					PickUpKnife();
				}
			}
			else
			{
				DevAutoWait = 0.f;
			}
		}
		return;
	}
	if (bStabStarted)
	{
		return;
	}
	if (StoryPawn->GetActorLocation().X < StoryBarrierX - 4.f)
	{
		StoryPawn->AddMovementInput(FVector(1.f, 0.f, 0.f), 1.f);
		if (CamRot.Pitch < -2.f)
		{
			SetControlRotation(FMath::RInterpTo(GetControlRotation(), FRotator(-4.f, 0.f, 0.f), DeltaSeconds, 1.5f));
		}
	}
	else
	{
		const FRotator AimRot = (VictimAim - CamLoc).Rotation();
		SetControlRotation(FMath::RInterpTo(GetControlRotation(), AimRot, DeltaSeconds, 4.f));
		if (AimTarget == EStoryAimTarget::Victim && HudSnapshot.bKillButton)
		{
			if (!bDevVictimPromptLogged)
			{
				bDevVictimPromptLogged = true;
				UE_LOG(LogNWS, Log, TEXT("NWS STORY DEV: victim prompt active."));
			}
			DevAutoWait += DeltaSeconds;
		}
		else
		{
			DevAutoWait = 0.f;
		}
		if (DevAutoWait > 4.0f)
		{
			BeginStab();
		}
	}
}

void ANWSStoryPlayerController::UpdateHudSnapshot()
{
	FStoryHudSnapshot Next;
	Next.FadeAlpha = 1.f - StorySmooth(0.f, StoryOpeningFadeSeconds, StoryTime);
	if (bStabStarted)
	{
		Next.FadeAlpha = FMath::Max(Next.FadeAlpha,
			FMath::Clamp((StabElapsed - StoryStabFadeStartTime) / (StoryStabBlackTime - StoryStabFadeStartTime), 0.f, 1.f));
	}

	Next.CrosshairAlpha = bStabStarted ? 0.f : StorySmooth(1.3f, 2.1f, StoryTime);
	AimTarget = EStoryAimTarget::None;
	if (!bStabStarted && StoryPawn && Next.CrosshairAlpha > 0.01f)
	{
		FVector CamLoc;
		FRotator CamRot;
		GetPlayerViewPoint(CamLoc, CamRot);
		const FVector Forward = CamRot.Vector();

		if (!bHasKnife && KnifeActor && !KnifeActor->IsHidden())
		{
			const FVector Center = KnifeActor->GetComponentsBoundingBox(true).GetCenter();
			const FVector To = Center - CamLoc;
			const float Distance = To.Size();
			const float Dot = Distance > 1.f ? FVector::DotProduct(Forward, To / Distance) : 0.f;
			if (Distance < 360.f && Dot > 0.982f)
			{
				FBox Box = KnifeActor->GetComponentsBoundingBox(true);
				const FVector Extent = Box.GetExtent();
				const FVector BoxCenter = Box.GetCenter();
				int32 VX = 0, VY = 0;
				GetViewportSize(VX, VY);
				if (VX > 0 && VY > 0)
				{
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
					else
					{
						Next.KeyPos = FVector2D((Min.X + Max.X) / (2.f * VX), (Min.Y + Max.Y) / (2.f * VY));
					}
					if (bAny)
					{
						Next.bHasTarget = true;
						Next.TargetBox = FBox2D(FVector2D(Min.X / VX, Min.Y / VY), FVector2D(Max.X / VX, Max.Y / VY));
						AimTarget = EStoryAimTarget::Knife;
					}
				}
			}
		}
		else if (bHasKnife && VictimActor)
		{
			const FVector VictimLoc = VictimActor->GetActorLocation();
			const FVector PawnLoc = StoryPawn->GetActorLocation();
			const float HorizontalDistance = FVector2D(PawnLoc.X - VictimLoc.X, PawnLoc.Y - VictimLoc.Y).Size();
			const FVector AimPoint = VictimLoc + FVector(0.f, 0.f, 112.f);
			const FVector To = AimPoint - CamLoc;
			const float Distance = To.Size();
			const float Dot = Distance > 1.f ? FVector::DotProduct(Forward, To / Distance) : 0.f;
			if (HorizontalDistance <= StoryKillRange && Dot > 0.990f)
			{
				FBox Box = VictimActor->GetComponentsBoundingBox(true);
				const FVector Extent = Box.GetExtent();
				const FVector BoxCenter = Box.GetCenter();
				int32 VX = 0, VY = 0;
				GetViewportSize(VX, VY);
				if (VX > 0 && VY > 0)
				{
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
					if (ProjectWorldLocationToScreen(AimPoint, KeyScreen, true))
					{
						Next.KeyPos = FVector2D(KeyScreen.X / VX, KeyScreen.Y / VY);
					}
					else
					{
						Next.KeyPos = FVector2D((Min.X + Max.X) / (2.f * VX), (Min.Y + Max.Y) / (2.f * VY));
					}
					if (bAny)
					{
						Next.bHasTarget = true;
						Next.TargetBox = FBox2D(FVector2D(Min.X / VX, Min.Y / VY), FVector2D(Max.X / VX, Max.Y / VY));
						Next.bKillButton = true;
						AimTarget = EStoryAimTarget::Victim;
					}
				}
			}
		}
	}
	else if (bStabStarted)
	{
		if (!bImpactTriggered && StabElapsed >= StoryStabImpactTime)
		{
			bImpactTriggered = true;
			if (StabSound)
			{
				UGameplayStatics::PlaySound2D(this, StabSound, 1.0f, 1.f, 0.f, nullptr, nullptr, false);
			}
			if (StoryPawn)
			{
				StoryPawn->TriggerImpactShake();
			}
		}
	}
	if (!bStabStarted && !bHouseTransitionRequested)
	{
		Next.bShowHoldProgress = true;
		Next.HoldProgress = FMath::Clamp(DreamSkipHold / 1.15f, 0.f, 1.f);
		Next.HoldLabel = FString(TEXT("УДЕРЖИВАЙТЕ X — ПРОПУСТИТЬ СОН"));
	}
	HudSnapshot = Next;
}

void ANWSStoryPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PauseToggleGuard > 0.f)
	{
		PauseToggleGuard = FMath::Max(0.f, PauseToggleGuard - DeltaSeconds);
	}
	if (!bPauseMenuOpen && !bHouseEndingShown && !bHouseOutroActive && !bForestEndingShown && !bForestFinaleActive
		&& PauseToggleGuard <= 0.f && !bReturningToMenu && !bHouseTransitionRequested
		&& StoryPawn && StoryHudWidget.IsValid() && WasInputKeyJustPressed(EKeys::Escape))
	{
		OpenStoryPause();
		return;
	}
	if (bPauseMenuOpen)
	{
		return;
	}
	if (bParkMode)
	{
		TickPark(DeltaSeconds);
		return;
	}
	if (bForestMode)
	{
		TickForest(DeltaSeconds);
		return;
	}
	if (bHouseMode)
	{
		TickHouse(DeltaSeconds);
		return;
	}
	if (bReturningToMenu || !StoryPawn || !StoryHudWidget.IsValid())
	{
		return;
	}
	StoryTime += DeltaSeconds;

	// Holding X skips the opening nightmare at any time before the stab begins.
	if (!bHouseTransitionRequested && !bStabStarted)
	{
		if (IsInputKeyDown(EKeys::X))
		{
			DreamSkipHold += DeltaSeconds;
			if (DreamSkipHold >= 1.15f)
			{
				DreamSkipHold = 0.f;
				UE_LOG(LogNWS, Log, TEXT("NWS STORY: opening dream skipped by holding X."));
				OpenHouseScene();
				return;
			}
		}
		else
		{
			DreamSkipHold = 0.f;
		}
	}

	if (bHouseTransitionRequested)
	{
		StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	const bool bCanControl = StoryTime >= StoryControlDelay && !bStabStarted;
	if (bDevAutoStory)
	{
		UpdateDevAutoStory(DeltaSeconds);
	}
	else if (bCanControl)
	{
		float MouseX = 0.f, MouseY = 0.f;
		GetInputMouseDelta(MouseX, MouseY);
		if (MouseX != 0.f || MouseY != 0.f)
		{
			FRotator Rotation = GetControlRotation();
			const float Sensitivity = MouseSensitivity * MouseSensitivityScale;
			Rotation.Yaw += MouseX * Sensitivity;
			Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + MouseY * Sensitivity, -68.f, 62.f);
			Rotation.Roll = 0.f;
			SetControlRotation(Rotation);
		}
		const float ForwardAxis = (IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
		const float RightAxis = (IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
		if (ForwardAxis != 0.f || RightAxis != 0.f)
		{
			const FRotationMatrix YawMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f));
			StoryPawn->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), ForwardAxis);
			StoryPawn->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), RightAxis);
		}
	}

	if (!bStabStarted)
	{
		FVector PawnLocation = StoryPawn->GetActorLocation();
		if (PawnLocation.X > StoryBarrierX)
		{
			PawnLocation.X = StoryBarrierX;
			StoryPawn->SetActorLocation(PawnLocation);
		}
	}

	UpdateHudSnapshot();

	if (!bStabStarted && !bDevAutoStory)
	{
		if (WasInputKeyJustPressed(EKeys::F))
		{
			if (AimTarget == EStoryAimTarget::Knife)
			{
				PickUpKnife();
			}
			else if (AimTarget == EStoryAimTarget::Victim && HudSnapshot.bKillButton)
			{
				BeginStab();
			}
		}
	}

	if (bStabStarted && !bHouseTransitionRequested)
	{
		StabElapsed += DeltaSeconds;
		UpdateHudSnapshot();
		if (StabElapsed >= StoryHouseLoadTime)
		{
			OpenHouseScene();
			return;
		}
	}
	StoryHudWidget->Invalidate(EInvalidateWidgetReason::Paint);
}
