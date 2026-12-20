#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NWSStoryPawn.generated.h"

class UCameraComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimSequence;

/**
 * Slow first-person pawn for story chapter I. The camera is at eye height and
 * the original story arm (a re-posed right arm from the Sarmat rig) is attached
 * to the camera with the kitchen knife in its Hand_R socket.
 */
UCLASS()
class NWS_API ANWSStoryPawn : public ACharacter
{
	GENERATED_BODY()

public:
	ANWSStoryPawn();

	virtual void Tick(float DeltaSeconds) override;

	void SetHoldingKnife(bool bHold);
	void PlayKnifeStab();
	void TriggerImpactShake();
	void ConfigureForHouse();
	void SetWakeView(bool bEnable, const FVector& RelativeLoc, const FRotator& RelativeRot);
	void SetMirrorBodyVisible(bool bVisible);
	void SetMirrorBodyWalking(bool bWalking);
	void SetFirstPersonFOV(float FOV);

private:
	UPROPERTY(VisibleAnywhere, Category = "NWS|Story")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, Category = "NWS|Story")
	TObjectPtr<USkeletalMeshComponent> FirstPersonArm;

	UPROPERTY(VisibleAnywhere, Category = "NWS|Story")
	TObjectPtr<UStaticMeshComponent> FirstPersonKnife;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> StoryArmMesh;

	UPROPERTY()
	TObjectPtr<UAnimSequence> StoryArmIdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> StoryArmStabAnimation;

	UPROPERTY(VisibleAnywhere, Category = "NWS|Story")
	TObjectPtr<USkeletalMeshComponent> MirrorBody;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> SarmatMirrorMesh;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatIdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatWalkAnimation;

	float ShakeTimeRemaining = 0.f;
	bool bHouseMode = false;
	bool bWakeCameraOverride = false;
	bool bMirrorBodyWalking = false;
	float BobSpeedDenominator = 72.f;
	FVector WakeRelativeLocation = FVector::ZeroVector;
	FRotator WakeRelativeRotation = FRotator::ZeroRotator;
};
