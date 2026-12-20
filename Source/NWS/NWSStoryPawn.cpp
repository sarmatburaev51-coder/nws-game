#include "NWSStoryPawn.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "NWS.h"
#include "UObject/ConstructorHelpers.h"

ANWSStoryPawn::ANWSStoryPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = 72.f;
		Movement->MaxAcceleration = 220.f;
		Movement->BrakingDecelerationWalking = 300.f;
		Movement->GroundFriction = 5.f;
		Movement->bOrientRotationToMovement = false;
		Movement->bCanWalkOffLedges = false;
		Movement->JumpZVelocity = 0.f;
		Movement->AirControl = 0.05f;
	}

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("StoryFirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(86.f);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ArmFinder(
		TEXT("/Game/NWS/Story/SK_StoryArmV4.SK_StoryArmV4"));
	if (ArmFinder.Succeeded())
	{
		StoryArmMesh = ArmFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: SK_StoryArm was not found in /Game/NWS/Story."));
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleFinder(
		TEXT("/Game/NWS/Story/AS_StoryArm_Idle.AS_StoryArm_Idle"));
	if (IdleFinder.Succeeded())
	{
		StoryArmIdleAnimation = IdleFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> StabFinder(
		TEXT("/Game/NWS/Story/AS_StoryArm_Stab.AS_StoryArm_Stab"));
	if (StabFinder.Succeeded())
	{
		StoryArmStabAnimation = StabFinder.Object;
	}

	FirstPersonArm = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("StoryFirstPersonArm"));
	FirstPersonArm->SetupAttachment(FirstPersonCamera);
	FirstPersonArm->SetRelativeLocation(FVector(0.f, 0.f, -160.f));
	FirstPersonArm->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	FirstPersonArm->SetOnlyOwnerSee(true);
	FirstPersonArm->SetCastShadow(false);
	FirstPersonArm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonArm->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	// The hand is intentionally invisible, but its bones must keep evaluating
	// so the knife attached to Hand_R follows the stab animation.
	FirstPersonArm->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FirstPersonArm->SetVisibility(false);
	if (StoryArmMesh)
	{
		FirstPersonArm->SetSkeletalMesh(StoryArmMesh);
	}
	// The Story-folder copies of the two material instances were imported
	// without their texture parameters; use the textured Sarmat originals.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> HoodieFound(
		TEXT("/Game/NWS/Characters/Sarmat/M_Hoodie.M_Hoodie"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SkinFound(
		TEXT("/Game/NWS/Characters/Sarmat/M_Skin.M_Skin"));
	if (HoodieFound.Succeeded())
	{
		FirstPersonArm->SetMaterial(0, HoodieFound.Object);
	}
	if (SkinFound.Succeeded())
	{
		FirstPersonArm->SetMaterial(1, SkinFound.Object);
	}

	FirstPersonKnife = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoryFirstPersonKnife"));
	FirstPersonKnife->SetupAttachment(FirstPersonArm, TEXT("Hand_R"));
	FirstPersonKnife->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonKnife->SetCastShadow(false);
	FirstPersonKnife->SetVisibility(false);
	// Grip across the palm, blade leaving the thumb side. The skeleton's local
	// bone space is metric under a 100x root scale, so the values are metres.
	FirstPersonKnife->SetRelativeLocation(FVector(-0.073f, 0.05f, -0.025f));
	FirstPersonKnife->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	FirstPersonKnife->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.01f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KnifeFinder(
		TEXT("/Game/NWS/Characters/Sarmat/SM_KitchenKnife.SM_KitchenKnife"));
	if (KnifeFinder.Succeeded())
	{
		FirstPersonKnife->SetStaticMesh(KnifeFinder.Object);
	}

	// A full Sarmat body is shown only for the mirror captures in the house.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SarmatFinder(
		TEXT("/Game/NWS/Characters/Sarmat/SK_Sarmat.SK_Sarmat"));
	if (SarmatFinder.Succeeded())
	{
		SarmatMirrorMesh = SarmatFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SarmatIdleFinder(
		TEXT("/Game/NWS/Characters/Sarmat/AS_Sarmat_Idle.AS_Sarmat_Idle"));
	if (SarmatIdleFinder.Succeeded())
	{
		SarmatIdleAnimation = SarmatIdleFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SarmatWalkFinder(
		TEXT("/Game/NWS/Characters/Sarmat/AS_Sarmat_Walk.AS_Sarmat_Walk"));
	if (SarmatWalkFinder.Succeeded())
	{
		SarmatWalkAnimation = SarmatWalkFinder.Object;
	}
	MirrorBody = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("StoryMirrorBody"));
	MirrorBody->SetupAttachment(GetCapsuleComponent());
	MirrorBody->SetRelativeLocation(FVector(0.f, 0.f, -88.f));
	MirrorBody->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	MirrorBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MirrorBody->SetCastShadow(false);
	MirrorBody->SetVisibility(true, false);
	MirrorBody->SetOwnerNoSee(true);
	MirrorBody->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	MirrorBody->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	if (SarmatMirrorMesh)
	{
		MirrorBody->SetSkeletalMesh(SarmatMirrorMesh);
	}
}

void ANWSStoryPawn::SetHoldingKnife(bool bHold)
{
	if (FirstPersonArm)
	{
		// The cutscene is intentionally handless: the arm still drives the knife
		// socket (and its animation) but its mesh is never shown.
		FirstPersonArm->SetVisibility(false, false);
		if (bHold)
		{
			FirstPersonArm->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (StoryArmIdleAnimation)
			{
				FirstPersonArm->PlayAnimation(StoryArmIdleAnimation, true);
			}
		}
		else
		{
			FirstPersonArm->Stop();
		}
	}
	if (FirstPersonKnife)
	{
		FirstPersonKnife->SetVisibility(bHold, true);
	}
}

void ANWSStoryPawn::PlayKnifeStab()
{
	if (FirstPersonArm && StoryArmStabAnimation)
	{
		FirstPersonArm->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		FirstPersonArm->PlayAnimation(StoryArmStabAnimation, false);
		if (UAnimSingleNodeInstance* SingleNode = FirstPersonArm->GetSingleNodeInstance())
		{
			SingleNode->SetPosition(0.f, false);
			SingleNode->SetPlayRate(1.f);
		}
	}
}

void ANWSStoryPawn::TriggerImpactShake()
{
	ShakeTimeRemaining = 0.32f;
}

void ANWSStoryPawn::ConfigureForHouse()
{
	bHouseMode = true;
	BobSpeedDenominator = 270.f;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = 270.f;
		Movement->MaxAcceleration = 1800.f;
		Movement->BrakingDecelerationWalking = 1500.f;
		Movement->GroundFriction = 6.f;
		Movement->bOrientRotationToMovement = false;
		Movement->bCanWalkOffLedges = true;
		Movement->JumpZVelocity = 380.f;
		Movement->AirControl = 0.25f;
	}
	if (MirrorBody)
	{
		MirrorBody->SetVisibility(true, false);
		MirrorBody->SetOwnerNoSee(true);
		MirrorBody->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		if (SarmatIdleAnimation)
		{
			MirrorBody->PlayAnimation(SarmatIdleAnimation, true);
		}
		bMirrorBodyWalking = false;
	}
}

void ANWSStoryPawn::SetWakeView(bool bEnable, const FVector& RelativeLoc, const FRotator& RelativeRot)
{
	bWakeCameraOverride = bEnable;
	if (!FirstPersonCamera)
	{
		return;
	}
	if (bEnable)
	{
		WakeRelativeLocation = RelativeLoc;
		WakeRelativeRotation = RelativeRot;
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetRelativeLocation(WakeRelativeLocation);
		FirstPersonCamera->SetRelativeRotation(WakeRelativeRotation);
	}
	else
	{
		FirstPersonCamera->bUsePawnControlRotation = true;
		FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
		FirstPersonCamera->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void ANWSStoryPawn::SetMirrorBodyVisible(bool bVisible)
{
	if (MirrorBody)
	{
		MirrorBody->SetVisibility(bVisible, false);
	}
}

void ANWSStoryPawn::SetFirstPersonFOV(float FOV)
{
	if (FirstPersonCamera)
	{
		FirstPersonCamera->SetFieldOfView(FMath::Clamp(FOV, 60.f, 110.f));
	}
}

void ANWSStoryPawn::SetMirrorBodyWalking(bool bWalking)
{
	if (bMirrorBodyWalking == bWalking || !MirrorBody)
	{
		return;
	}
	bMirrorBodyWalking = bWalking;
	UAnimSequence* Animation = bWalking ? SarmatWalkAnimation.Get() : SarmatIdleAnimation.Get();
	if (Animation)
	{
		MirrorBody->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		MirrorBody->PlayAnimation(Animation, true);
	}
}

void ANWSStoryPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FirstPersonCamera)
	{
		return;
	}
	if (bWakeCameraOverride)
	{
		FirstPersonCamera->SetRelativeLocation(WakeRelativeLocation);
		FirstPersonCamera->SetRelativeRotation(WakeRelativeRotation);
		return;
	}
	FVector CameraOffset(0.f, 0.f, 64.f);
	const float GroundSpeed = GetVelocity().Size2D();
	if (GroundSpeed > 10.f)
	{
		const float Phase = GetWorld() ? GetWorld()->GetTimeSeconds() * 5.2f : 0.f;
		const float Amount = FMath::Clamp(GroundSpeed / BobSpeedDenominator, 0.f, 1.2f);
		CameraOffset.Z += FMath::Sin(Phase) * 0.75f * Amount;
		CameraOffset.Y += FMath::Sin(Phase * 0.5f) * 0.30f * Amount;
	}
	if (ShakeTimeRemaining > 0.f)
	{
		ShakeTimeRemaining = FMath::Max(0.f, ShakeTimeRemaining - DeltaSeconds);
		const float K = ShakeTimeRemaining / 0.32f;
		const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		CameraOffset += FVector(
			FMath::Sin(T * 71.f) * 1.7f,
			FMath::Cos(T * 57.f) * 1.3f,
			FMath::Sin(T * 83.f) * 1.5f) * K * K;
	}
	FirstPersonCamera->SetRelativeLocation(CameraOffset);
}
