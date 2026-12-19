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
	void BeginEnding();
	void ReturnToMainMenu();
	void StopStoryAudio();
	void UpdateHudSnapshot();
	void UpdateDevAutoStory(float DeltaSeconds);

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

	TSharedPtr<SNWSStoryHud> StoryHudWidget;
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
	float EndingStartedAt = 0.f;
	float DevAutoWait = 0.f;
	bool bHasKnife = false;
	bool bStabStarted = false;
	bool bImpactTriggered = false;
	bool bEndingShown = false;
	bool bReturningToMenu = false;
	bool bDevAutoStory = false;
	bool bDevVictimPromptLogged = false;
};
