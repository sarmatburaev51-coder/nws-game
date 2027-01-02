#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NWSStoryPlayerController.generated.h"

class ANWSStoryPawn;
class SNWSStoryHud;
class UAudioComponent;
class USoundBase;
class AStaticMeshActor;
class ASkeletalMeshActor;
class ASceneCapture2D;
class UTextureRenderTarget2D;
class UTexture2D;
class UMaterialInstanceDynamic;
class SNWSStoryPause;
class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class APointLight;
class APostProcessVolume;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** Quest items for the school-morning sequence. */
enum class EHouseQuestItem : uint8
{
	None,
	Algebra,
	Literature,
	History,
	Board,
	Knife,
	Bread,
	Butter,
	Sandwich
};

/** What the house HUD is aimed at right now. */
enum class EHouseInteractKind : uint8
{
	None,
	Pickable,
	Backpack,
	PrepStation,
	Fridge,
	FrontDoor
};

/** Per-frame state consumed by the code-painted story HUD. */
struct FStoryHudSnapshot
{
	float CrosshairAlpha = 0.f;
	float FadeAlpha = 1.f;
	bool bHasTarget = false;
	FBox2D TargetBox = FBox2D(ForceInit);
	FVector2D KeyPos = FVector2D::ZeroVector;
	bool bKillButton = false;
	bool bEnding = false;
	float EndingAlpha = 0.f;
	bool bHouseMode = false;
	bool bCarryingItem = false;
	bool bChargingThrow = false;
	float ThrowCharge = 0.f;
	FString TargetVerb;
	FString ObjectiveMain;
	TArray<FString> ObjectiveItems;
	int32 ObjectiveCurrent = 0;
	FString ObjectiveDetail;
	float ObjectiveAlpha = 0.f;
	bool bShowHoldProgress = false;
	float HoldProgress = 0.f;
	FString HoldLabel;
	bool bCutscene = false;
	UTexture2D* CutsceneTexture = nullptr;
	float CutsceneShotTime = 0.f;
	float CutsceneShotDuration = 1.f;
	float CutsceneElapsed = 0.f;
	int32 CutsceneShotIndex = 0;
	FString CutsceneCaption;
	float CutsceneCaptionAlpha = 1.f;
	bool bForestMode = false;
	UTexture2D* ForestStaticTexture = nullptr;
	float ForestStaticAlpha = 0.f;
	bool bParkMode = false;
	FString ParkSubtitle;
	float ParkSubtitleAlpha = 0.f;
	FString ParkObjective;
	float ParkObjectiveAlpha = 0.f;
	bool bParkCaughtEnding = false;
	bool bParkEntityHunting = false;
	float ParkGlitchTime = 0.f;
	TArray<FVector2D> ParkGlitchAnchors;
};

/**
 * Story chapter I: white platform in the sky, a knife on the floor, a quiet
 * person at the far end, a slow first-person approach and one unavoidable act.
 */
UCLASS()
class NWS_API ANWSStoryPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANWSStoryPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	FStoryHudSnapshot GetHudSnapshot() const { return HudSnapshot; }

private:
	void BuildStoryWorld();
	void SpawnStoryPawn();
	void CreateStoryHud();
	void PickUpKnife();
	void BeginStab();
	void OpenHouseScene();
	void ReturnToMainMenu();
	void StopStoryAudio();
	void UpdateHudSnapshot();
	void UpdateDevAutoStory(float DeltaSeconds);
	void BeginHouseScene();
	void BuildHouseWorld();
	void SpawnHousePawn();
	void TickHouse(float DeltaSeconds);
	void UpdateHouseHudSnapshot();
	void PickUpHouseObject(AActor* Actor);
	void ThrowHeldHouseObject();
	void SetupHouseMirrors();
	void UpdateHouseMirrors();
	void UpdateHouseWakeCamera(float Time);
	void UpdateDevHouseTour(float DeltaSeconds);
	void LoadStorySettings();
	void SaveStorySettings();
	void ApplyStorySettings();
	void OpenStoryPause();
	void CloseStoryPause();
	void ExitStoryFromPause();
	EHouseQuestItem GetHouseQuestKind(AActor* Actor) const;
	bool IsIngredientPlaced(EHouseQuestItem Kind) const;
	void TickHouseKnifeVision(float DeltaSeconds);
	void UpdateHouseDeviceAnimations(float DeltaSeconds);
	void LogHouseDevState(float DeltaSeconds);
	void PlaceHeldQuestItem();
	void EatSandwich();
	void ToggleHouseFridge();
	void OpenHouseFrontDoor();
	void StartHouseEnding();
	void StartHouseOutro();
	void TickHouseOutro(float DeltaSeconds);
	void StartSchoolCutscene();
	void FinishSchoolCutscene(bool bSkipped);
	void OpenForestScene();
	void BeginForestScene();
	void BuildForestWorld();
	void SpawnForestPawn();
	void TickForest(float DeltaSeconds);
	void UpdateForestEnvironment(float DeltaSeconds);
	void UpdateForestHudSnapshot();
	void LogForestDevState(float DeltaSeconds);
	void UpdateForestStreaming(bool bForce = false);
	void RegenerateForestBehind(bool bFromTurn = true);
	void RebuildForestInstances();
	void HideForestSchool();
	void TriggerForestFinale();
	void FinishForestFinale();
	FVector ChooseForestRevealPoint() const;
	void BeginParkScene();
	void BuildParkWorld();
	void SpawnParkPawn();
	void TickPark(float DeltaSeconds);
	void UpdateParkHudSnapshot();
	void SpawnParkEntity();
	void TickParkEntity(float DeltaSeconds);
	void UpdateParkAura();
	void UpdateParkStickPose();
	void BeginParkCaught();

	UPROPERTY()
	TObjectPtr<ANWSStoryPawn> StoryPawn;

	UPROPERTY()
	TObjectPtr<AActor> VictimActor;

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> KnifeActor;

	UPROPERTY()
	TObjectPtr<USoundBase> WindSound;

	UPROPERTY()
	TObjectPtr<USoundBase> TensionSound;

	UPROPERTY()
	TObjectPtr<USoundBase> KillMusicSound;

	UPROPERTY()
	TObjectPtr<USoundBase> StabSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> WindAudio;

	UPROPERTY()
	TObjectPtr<UAudioComponent> TensionAudio;

	UPROPERTY()
	TObjectPtr<UAudioComponent> KillMusicAudio;

	UPROPERTY()
	TObjectPtr<USoundBase> PantSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> PantAudio;

	UPROPERTY()
	TObjectPtr<USoundBase> HouseThemeSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> HouseThemeAudio;

	UPROPERTY()
	TObjectPtr<USoundBase> HouseThemeDistortedSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> HouseThemeDistortedAudio;

	UPROPERTY()
	TObjectPtr<USoundBase> SchoolPianoSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> SchoolPianoAudio;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> SchoolCutsceneTextures;

	UPROPERTY()
	TObjectPtr<USoundBase> SlenderStaticSound;

	UPROPERTY()
	TObjectPtr<UAudioComponent> SlenderStaticAudio;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ForestWindAudio;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> ForestSun;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> ForestMoon;

	UPROPERTY()
	TObjectPtr<ASkyLight> ForestSkyLight;

	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> ForestFog;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> ForestPostProcess;

	UPROPERTY()
	TObjectPtr<APointLight> ForestSlenderLight;

	UPROPERTY()
	TObjectPtr<AActor> ForestSlenderRoot;

	UPROPERTY()
	TObjectPtr<AActor> ForestGroundActor;

	UPROPERTY()
	TObjectPtr<AActor> ForestInstancesActor;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ForestTrunks;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ForestTrees;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ForestRocks;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ForestGroundPatches;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ParkTrunks;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ParkTrees;

	UPROPERTY()
	TObjectPtr<AActor> ParkInstancesActor;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ParkMusicAudio;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ParkWindAudio;

	UPROPERTY()
	TObjectPtr<AActor> ParkStickActor;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ParkAuraParts;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ParkStickLimbs;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ParkStickJoints;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> ForestStaticTextures;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> ForestSchoolActors;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> HousePickables;

	UPROPERTY()
	TObjectPtr<AActor> HeldHouseObject;

	UPROPERTY()
	TArray<TObjectPtr<ASceneCapture2D>> MirrorCaptureActors;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> MirrorPlanes;

	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> MirrorTargets;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MirrorMaterials;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> TextbookActors;

	UPROPERTY()
	TObjectPtr<AActor> BackpackActor;

	UPROPERTY()
	TObjectPtr<AActor> BoardActor;

	UPROPERTY()
	TObjectPtr<AActor> QuestKnifeActor;

	UPROPERTY()
	TObjectPtr<AActor> BreadActor;

	UPROPERTY()
	TObjectPtr<AActor> ButterActor;

	UPROPERTY()
	TObjectPtr<AActor> SandwichActor;

	UPROPERTY()
	TObjectPtr<AActor> FridgeDoorActor;

	UPROPERTY()
	TObjectPtr<AActor> FridgeHandleActor;

	UPROPERTY()
	TObjectPtr<AActor> FrontDoorActor;

	TSharedPtr<SNWSStoryHud> StoryHudWidget;
	TSharedPtr<SNWSStoryPause> PauseMenuWidget;
	FStoryHudSnapshot HudSnapshot;

	enum class EStoryAimTarget : uint8
	{
		None,
		Knife,
		Victim
	};
	EStoryAimTarget AimTarget = EStoryAimTarget::None;

	float StoryTime = 0.f;
	float StabElapsed = 0.f;
	float DevAutoWait = 0.f;
	bool bHasKnife = false;
	bool bStabStarted = false;
	bool bImpactTriggered = false;
	bool bHouseTransitionRequested = false;
	bool bReturningToMenu = false;
	bool bDevAutoStory = false;
	bool bDevVictimPromptLogged = false;

	// House / waking scene state.
	bool bHouseMode = false;
	bool bHouseWakeFinished = false;
	bool bHousePantStarted = false;
	bool bHouseChargingThrow = false;
	bool bDevAutoHouse = false;
	bool bDevHouseStartedWalk = false;
	bool bHouseThemeStarted = false;
	int32 AimedHouseIndex = INDEX_NONE;
	int32 DevHouseStop = 0;
	float HouseTime = 0.f;
	float HouseThrowCharge = 0.f;
	float DevHouseWait = 0.f;
	float DevHouseStopTime = 0.f;
	float HouseLogAccum = 0.f;
	TArray<FVector> MirrorCenters;
	TArray<FVector> MirrorNormals;
	bool bDevHouseTour = false;
	bool bPauseMenuOpen = false;
	float PauseToggleGuard = 0.f;
	float MouseSensitivityScale = 1.f;
	float StoryMasterVolume = 0.9f;
	float StoryFieldOfView = 86.f;

	// School-morning quest state.
	EHouseQuestItem HeldQuestItem = EHouseQuestItem::None;
	EHouseInteractKind AimedHouseInteract = EHouseInteractKind::None;
	int32 QuestStage = 0; // 0 = backpack, 1 = breakfast, 2 = leave the house
	bool bBook1Placed = false;
	bool bBook2Placed = false;
	bool bBook3Placed = false;
	bool bBoardPlaced = false;
	bool bKnifePlaced = false;
	bool bBreadPlaced = false;
	bool bButterPlaced = false;
	bool bSandwichMade = false;
	bool bSandwichEaten = false;
	bool bKnifeVisionActive = false;
	bool bKnifeVisionSeen = false;
	float KnifeVisionTime = 0.f;
	float KnifeVisionEndTime = -1.f;
	float HouseVisionDarkness = 0.f;
	bool bFridgeOpen = false;
	float FridgeOpenAlpha = 0.f;
	bool bFrontDoorOpen = false;
	float FrontDoorOpenAlpha = 0.f;
	float SandwichCraftProgress = 0.f;
	bool bHouseEndingShown = false;
	float HouseEndingStartedAt = 0.f;
	float DreamSkipHold = 0.f;
	float HouseThemeStartHouseTime = 0.f;
	bool bHouseOutroActive = false;
	float HouseOutroStartTime = 0.f;
	bool bHouseCutsceneActive = false;
	float HouseCutsceneElapsed = 0.f;
	float HouseCutsceneSkipHold = 0.f;
	int32 HouseCutsceneLoggedShot = -1;
	bool bDevHouseOutro = false;
	bool bHouseCheatAllDone = false;

	// School forest / finale state.
	bool bForestMode = false;
	bool bForestEndingShown = false;
	bool bForestFinaleActive = false;
	bool bForestDeep = false;
	bool bForestSchoolGone = false;
	bool bForestHasLeftGates = false;
	float ForestTime = 0.f;
	float ForestEndingStartedAt = 0.f;
	float ForestTimeScale = 1.f;
	float ForestFinaleAt = 600.f;
	float ForestFinaleElapsed = 0.f;
	float ForestFinaleDuration = 8.31f;
	float ForestTurnAccum = 0.f;
	float ForestLastYaw = 0.f;
	float ForestRegenCooldown = 0.f;
	float ForestStreamTimer = 0.f;
	float ForestLogAccum = 0.f;
	float ForestWarmupTimer = 0.f;
	float ForestWalkRegenTimer = 0.f;
	int32 ForestCellX = 1000000;
	int32 ForestCellY = 1000000;
	bool bDevForestAuto = false;
	TMap<FIntPoint, int32> ForestCellEpochs;
	TSet<FIntPoint> ForestActiveCells;
	// Chapter II — empty Victory Park in Mozdok.
	bool bParkMode = false;
	float ParkTime = 0.f;
	float ParkFadeAlpha = 1.f;
	float ParkLogAccum = 0.f;
	bool bParkEntityHunting = false;
	bool bParkCaught = false;
	float ParkCaughtElapsed = 0.f;
	float ParkEntityHeading = -1.f;
	float ParkEntityAuraTime = 0.f;
	float ParkEntityWalkPhase = 0.f;
	TArray<FVector> ParkAuraBaseLocations;
	TArray<FVector> ParkAuraBaseScales;
	TArray<FVector> ParkStickAnchors;
	FString HouseCheatBuffer;
	FString ForestCheatBuffer;
};
