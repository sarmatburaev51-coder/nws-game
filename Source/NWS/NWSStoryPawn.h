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

	float ShakeTimeRemaining = 0.f;
};
