#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "NWSCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USoundBase;
class UAnimSequence;
class UStaticMeshComponent;
struct FInputActionValue;

/**
 * Player-controlled survivor (Quinn / Varya) or killer (Sarmat) with an over-the-shoulder
 * third-person camera. WASD moves, Shift sprints, mouse looks and zooms.
 */
UCLASS()
class NWS_API ANWSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ANWSCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Applies the role chosen on the menu: "Survivor" (Quinn) or "Killer" (Sarmat). */
	void ApplyRole(const FString& RoleId, const FString& CharacterId);
	bool IsKiller() const { return bIsKiller; }

	/** Emote support (currently Macarena is authored for the Sarmat skeleton). */
	bool CanPlayEmotes() const;
	bool StartEmote(const FString& EmoteId);
	void StopEmote();
	void StopEmoteAndMovement();
	bool IsEmoting() const { return bIsEmoting; }

	/** Multiplayer match state. */
	int32 GetHealth() const { return Health; }
	bool IsDead() const { return bIsDead; }
	bool IsInShadowMode() const { return bInShadowMode; }
	bool IsStunned() const { return bIsStunned; }
	bool IsBeingWatched() const { return bBeingWatched; }
	bool IsSlowed() const;
	bool IsInShadowLight() const;

	/** Server-side knife damage entry point. */
	void ApplyKnifeHit(ANWSCharacter* Attacker);

	UFUNCTION(Server, Reliable)
	void ServerKillerAttack();

	/** Replicates the knife swing to every machine that sees Sarmat. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastKnifeAttack();

	UFUNCTION(Server, Reliable)
	void ServerToggleShadow();

	UFUNCTION(Server, Unreliable)
	void ServerReportAim(FVector AimDirection);

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void AddInputMappingContexts();

	void StartSprint();
	void StopSprint();
	void ZoomIn();
	void ZoomOut();
	void PlayFootstep();
	void AttackPressed();
	void PlayKnifeAttackAnimation();
	void ShadowTogglePressed();
	void UpdateMovementSpeed();
	void UpdateShadowVisuals();
	void SetShadowModeServer(bool bEnable);
	void ForceExitShadowWithStun();
	void EndShadowStun();
	void ApplyDeadState();
	bool IsBeingWatchedBySurvivor() const;

	void ApplyRoleVisuals(const FString& RoleId);

	UFUNCTION()
	void OnRep_ReplicatedRoleId();
	UFUNCTION()
	void OnRep_ReplicatedCharacterId();
	UFUNCTION()
	void OnRep_Health();
	UFUNCTION()
	void OnRep_ShadowMode();
	UFUNCTION()
	void OnRep_Stunned();
	UFUNCTION()
	void OnRep_Dead();

	/** Camera boom that keeps the camera behind the survivor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NWS|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	/** Third-person follow camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NWS|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Input")
	TObjectPtr<UInputMappingContext> MouseLookMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Audio")
	TArray<TObjectPtr<USoundBase>> FootstepSounds;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> SarmatMesh;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatIdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatWalkAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatMacarenaAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SarmatAttackAnimation;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> VaryaMesh;

	UPROPERTY()
	TObjectPtr<UAnimSequence> VaryaIdleAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> VaryaWalkAnimation;

	/** Normal movement speed in cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "NWS|Movement")
	float WalkSpeed = 500.f;

	/** Speed while Shift is held, in cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "NWS|Movement")
	float SprintSpeed = 850.f;

	/** How far the camera boom moves per mouse-wheel notch. */
	UPROPERTY(EditDefaultsOnly, Category = "NWS|Camera")
	float CameraZoomStep = 55.f;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Camera")
	float MinCameraBoomLength = 220.f;

	UPROPERTY(EditDefaultsOnly, Category = "NWS|Camera")
	float MaxCameraBoomLength = 820.f;

	/** Set on the server and replicated so clients apply the same mesh/animations. */
	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedRoleId)
	FString ReplicatedRoleId;

	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedCharacterId)
	FString ReplicatedCharacterId = TEXT("Alina");

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	int32 Health = 15;

	UPROPERTY(ReplicatedUsing = OnRep_ShadowMode)
	bool bInShadowMode = false;

	UPROPERTY(ReplicatedUsing = OnRep_Stunned)
	bool bIsStunned = false;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bIsDead = false;

	/** Server-computed: a living survivor is currently looking at Sarmat. */
	UPROPERTY(Replicated)
	bool bBeingWatched = false;

	UPROPERTY(VisibleAnywhere, Category = "NWS|Combat")
	TObjectPtr<UStaticMeshComponent> KnifeMesh;

private:
	bool bIsSprinting = false;
	float FootstepDistance = 0.f;
	bool bIsKiller = false;
	bool bIsVarya = false;
	bool bKillerWalking = false;
	bool bVaryaWalking = false;
	bool bIsAttacking = false;
	float AttackAnimationEndTime = 0.f;
	bool bIsEmoting = false;
	FString CurrentEmote;
	FVector ServerAimDirection = FVector::ForwardVector;
	float LastAimReportTime = -10.f;
	float LastWatchCheckTime = -10.f;
	float LastAttackTime = -10.f;
	float DevNextAutoAttackTime = 0.f;
	FTimerHandle ShadowStunTimerHandle;
};
