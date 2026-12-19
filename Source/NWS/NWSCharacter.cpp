#include "NWSCharacter.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NWS.h"
#include "NWSShadowRules.h"
#include "NWSMultiplayerGameState.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ANWSCharacter::ANWSCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 560.f, 0.f);
	Movement->AirControl = 0.35f;
	Movement->MaxWalkSpeed = WalkSpeed;
	Movement->MinAnalogWalkSpeed = 20.f;
	Movement->BrakingDecelerationWalking = 2000.f;
	Movement->BrakingDecelerationFalling = 1500.f;
	Movement->MaxAcceleration = 2200.f;

	// The prototype arena is built locally on every machine, so the client's
	// walking base (floor actor) does not exist on the server. Standard movement
	// correction cannot resolve that base and spams ClientAdjustPosition errors.
	// For this cooperative prototype movement is client-authoritative: server
	// error corrections are disabled and the server adopts the simulated client
	// position after receiving a move. Cheats are out of scope for the prototype.
	Movement->bIgnoreClientMovementErrorChecksAndCorrection = true;
	Movement->bClientIgnoreMovementCorrections = true;
	Movement->bServerAcceptClientAuthoritativePosition = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 420.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 55.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;
	CameraBoom->CameraLagMaxDistance = 80.f;
	CameraBoom->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(90.f);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Official UE mannequin and its unarmed locomotion animation blueprint.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	if (MeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshFinder.Object);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: SKM_Quinn_Simple was not found in /Game/Characters."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimBlueprint> AnimBlueprintFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed"));
	if (AnimBlueprintFinder.Succeeded() && AnimBlueprintFinder.Object->GeneratedClass != nullptr)
	{
		GetMesh()->SetAnimInstanceClass(AnimBlueprintFinder.Object->GeneratedClass);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: ABP_Unarmed was not found in /Game/Characters."));
	}

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> DefaultIMCFinder(
		TEXT("/Game/Input/IMC_Default.IMC_Default"));
	if (DefaultIMCFinder.Succeeded())
	{
		DefaultMappingContext = DefaultIMCFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MouseIMCFinder(
		TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	if (MouseIMCFinder.Succeeded())
	{
		MouseLookMappingContext = MouseIMCFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> MoveFinder(
		TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	if (MoveFinder.Succeeded())
	{
		MoveAction = MoveFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> LookFinder(
		TEXT("/Game/Input/Actions/IA_Look.IA_Look"));
	if (LookFinder.Succeeded())
	{
		LookAction = LookFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> MouseLookFinder(
		TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	if (MouseLookFinder.Succeeded())
	{
		MouseLookAction = MouseLookFinder.Object;
	}

	// Footstep variations are imported by Tools/build_audio_assets.py.
	static ConstructorHelpers::FObjectFinder<USoundBase> Footstep1(
		TEXT("/Game/NWS/Audio/SW_Footstep_01.SW_Footstep_01"));
	if (Footstep1.Succeeded())
	{
		FootstepSounds.Add(Footstep1.Object);
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> Footstep2(
		TEXT("/Game/NWS/Audio/SW_Footstep_02.SW_Footstep_02"));
	if (Footstep2.Succeeded())
	{
		FootstepSounds.Add(Footstep2.Object);
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> Footstep3(
		TEXT("/Game/NWS/Audio/SW_Footstep_03.SW_Footstep_03"));
	if (Footstep3.Succeeded())
	{
		FootstepSounds.Add(Footstep3.Object);
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> Footstep4(
		TEXT("/Game/NWS/Audio/SW_Footstep_04.SW_Footstep_04"));
	if (Footstep4.Succeeded())
	{
		FootstepSounds.Add(Footstep4.Object);
	}

	// Sarmat, the playable killer. The model and its Idle/Walk cycles are
	// imported from the supplied Blender file by Tools/blender_sarmat_export.py.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SarmatMeshFinder(
		TEXT("/Game/NWS/Characters/Sarmat/SK_Sarmat.SK_Sarmat"));
	if (SarmatMeshFinder.Succeeded())
	{
		SarmatMesh = SarmatMeshFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: SK_Sarmat was not found in /Game/NWS/Characters/Sarmat."));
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

	static ConstructorHelpers::FObjectFinder<UAnimSequence> SarmatMacarenaFinder(
		TEXT("/Game/NWS/Characters/Sarmat/AS_Sarmat_Macarena.AS_Sarmat_Macarena"));
	if (SarmatMacarenaFinder.Succeeded())
	{
		SarmatMacarenaAnimation = SarmatMacarenaFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: AS_Sarmat_Macarena was not found in /Game/NWS/Characters/Sarmat."));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> SarmatAttackFinder(
		TEXT("/Game/NWS/Characters/Sarmat/AS_Sarmat_Attack.AS_Sarmat_Attack"));
	if (SarmatAttackFinder.Succeeded())
	{
		SarmatAttackAnimation = SarmatAttackFinder.Object;
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: AS_Sarmat_Attack was not found in /Game/NWS/Characters/Sarmat."));
	}

	// Varya is a separate rigged survivor sourced from the supplied teen_girl FBX.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> VaryaMeshFinder(
		TEXT("/Game/NWS/Characters/Varya/SK_Varya.SK_Varya"));
	if (VaryaMeshFinder.Succeeded())
	{
		VaryaMesh = VaryaMeshFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> VaryaIdleFinder(
		TEXT("/Game/NWS/Characters/Varya/AS_Varya_Idle.AS_Varya_Idle"));
	if (VaryaIdleFinder.Succeeded())
	{
		VaryaIdleAnimation = VaryaIdleFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> VaryaWalkFinder(
		TEXT("/Game/NWS/Characters/Varya/AS_Varya_Walk.AS_Varya_Walk"));
	if (VaryaWalkFinder.Succeeded())
	{
		VaryaWalkAnimation = VaryaWalkFinder.Object;
	}

	// Kitchen knife imported from the supplied kitchen_knife.fbx. It is attached
	// to the Sarmat Hand_R socket when the killer role is applied.
	KnifeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KnifeMesh"));
	KnifeMesh->SetupAttachment(GetMesh());
	KnifeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KnifeMesh->SetCastShadow(true);
	KnifeMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KnifeFinder(
		TEXT("/Game/NWS/Characters/Sarmat/SM_KitchenKnife.SM_KitchenKnife"));
	if (KnifeFinder.Succeeded())
	{
		KnifeMesh->SetStaticMesh(KnifeFinder.Object);
	}
	else
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS: SM_KitchenKnife was not found in /Game/NWS/Characters/Sarmat."));
	}
	// Sarmat's imported skeleton expresses local bone space in metres under a
	// 100x root scale. The mesh asset itself is in centimetres, so the socket
	// relative scale is 0.01; otherwise the knife becomes 35 metres long.
	KnifeMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.01f));
}

void ANWSCharacter::ApplyRole(const FString& RoleId, const FString& CharacterId)
{
	const bool bKillerRole = RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
	ReplicatedRoleId = bKillerRole
		? FString(TEXT("Killer"))
		: FString(TEXT("Survivor"));
	ReplicatedCharacterId = CharacterId.IsEmpty()
		? (bKillerRole ? FString(TEXT("Sarmat")) : FString(TEXT("Alina")))
		: CharacterId;
	ApplyRoleVisuals(ReplicatedRoleId);

	UE_LOG(LogNWS, Log, TEXT("NWS: Character configured as %s (asset '%s')."),
		bIsKiller ? TEXT("killer") : TEXT("survivor"), *CharacterId);
}

void ANWSCharacter::ApplyRoleVisuals(const FString& RoleId)
{
	bIsKiller = RoleId.Equals(TEXT("Killer"), ESearchCase::IgnoreCase);
	// The supplied Varya model is the visual body for the survivor role; the
	// roster character id still selects the displayed name in the HUD.
	bIsVarya = !bIsKiller && VaryaMesh != nullptr;
	bIsEmoting = false;
	bIsAttacking = false;
	AttackAnimationEndTime = 0.f;
	CurrentEmote.Reset();

	if (bIsKiller)
	{
		if (SarmatMesh)
		{
			GetMesh()->SetSkeletalMesh(SarmatMesh);
			GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
			GetMesh()->SetAnimInstanceClass(nullptr);
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			bKillerWalking = false;
			if (SarmatIdleAnimation)
			{
				GetMesh()->PlayAnimation(SarmatIdleAnimation, true);
			}
			if (KnifeMesh && GetMesh()->DoesSocketExist(TEXT("Hand_R")))
			{
				KnifeMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Hand_R"));
				// Blade runs along the hand's fingers (+Y); +90 yaw turns the
				// imported +X blade axis into that direction. The pivot sits at
				// the cutting edge, so shift the handle into the palm and lower
				// the blade to centre the grip.
				KnifeMesh->SetRelativeLocation(FVector(0.f, 0.12f, -0.025f));
				KnifeMesh->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
				KnifeMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.01f));
			}
		}
		else
		{
			UE_LOG(LogNWS, Error, TEXT("NWS: Sarmat mesh is missing; killer role falls back to Quinn."));
		}

		WalkSpeed = 320.f;
		SprintSpeed = 520.f;
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->MaxAcceleration = 1500.f;
			Movement->BrakingDecelerationWalking = 1400.f;
		}
		if (CameraBoom)
		{
			CameraBoom->TargetArmLength = 470.f;
			CameraBoom->SocketOffset = FVector(0.f, 0.f, 62.f);
		}
		if (FollowCamera)
		{
			FollowCamera->SetFieldOfView(92.f);
		}
	}
	else if (bIsVarya)
	{
		GetMesh()->SetSkeletalMesh(VaryaMesh);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
		GetMesh()->SetAnimInstanceClass(nullptr);
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		bVaryaWalking = false;
		if (VaryaIdleAnimation)
		{
			GetMesh()->PlayAnimation(VaryaIdleAnimation, true);
		}
		if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
		{
			SingleNode->SetPlayRate(1.f);
		}
	}
	else if (bIsKiller == false)
	{
		// A previous OnRep may have applied Varya before the character-id
		// arrived; fall back to the standard Quinn survivor for everyone else.
		if (USkeletalMesh* QuinnMesh = LoadObject<USkeletalMesh>(
			nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")))
		{
			GetMesh()->SetSkeletalMesh(QuinnMesh);
			GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
		}
		if (UAnimBlueprint* QuinnAnim = LoadObject<UAnimBlueprint>(
			nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed")))
		{
			if (QuinnAnim->GeneratedClass != nullptr)
			{
				GetMesh()->SetAnimInstanceClass(QuinnAnim->GeneratedClass);
			}
		}
	}

	UpdateMovementSpeed();
	UpdateShadowVisuals();
}

void ANWSCharacter::OnRep_ReplicatedRoleId()
{
	ApplyRoleVisuals(ReplicatedRoleId);
}

void ANWSCharacter::OnRep_ReplicatedCharacterId()
{
	ApplyRoleVisuals(ReplicatedRoleId);
}

void ANWSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ANWSCharacter, ReplicatedRoleId);
	DOREPLIFETIME(ANWSCharacter, ReplicatedCharacterId);
	DOREPLIFETIME(ANWSCharacter, Health);
	DOREPLIFETIME(ANWSCharacter, bInShadowMode);
	DOREPLIFETIME(ANWSCharacter, bIsStunned);
	DOREPLIFETIME(ANWSCharacter, bIsDead);
	DOREPLIFETIME(ANWSCharacter, bBeingWatched);
}

bool ANWSCharacter::CanPlayEmotes() const
{
	return bIsKiller && !bIsDead && !bIsStunned && !bInShadowMode && !bIsAttacking
		&& SarmatMacarenaAnimation != nullptr && GetMesh() != nullptr;
}

bool ANWSCharacter::StartEmote(const FString& EmoteId)
{
	if (!CanPlayEmotes() || !EmoteId.Equals(TEXT("Macarena"), ESearchCase::IgnoreCase))
	{
		return false;
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || !Movement->IsMovingOnGround())
	{
		return false;
	}

	if (bIsEmoting)
	{
		StopEmote();
	}

	Movement->StopMovementImmediately();
	bIsEmoting = true;
	CurrentEmote = EmoteId;
	bKillerWalking = false;
	FootstepDistance = 0.f;

	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->PlayAnimation(SarmatMacarenaAnimation, true);
	if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
	{
		SingleNode->SetPlayRate(1.f);
	}

	UE_LOG(LogNWS, Log, TEXT("NWS: Emote '%s' started."), *EmoteId);
	return true;
}

void ANWSCharacter::StopEmote()
{
	if (!bIsEmoting)
	{
		return;
	}

	bIsEmoting = false;
	CurrentEmote.Reset();
	bKillerWalking = false;

	if (bIsKiller)
	{
		if (SarmatIdleAnimation)
		{
			GetMesh()->PlayAnimation(SarmatIdleAnimation, true);
			if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
			{
				SingleNode->SetPlayRate(1.f);
			}
		}
	}

	UE_LOG(LogNWS, Log, TEXT("NWS: Emote stopped."));
}

void ANWSCharacter::StopEmoteAndMovement()
{
	StopEmote();
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
}

void ANWSCharacter::AddInputMappingContexts()
{
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
			if (MouseLookMappingContext)
			{
				Subsystem->AddMappingContext(MouseLookMappingContext, 0);
			}
		}
	}
}

void ANWSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	AddInputMappingContexts();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS: Enhanced Input component was not found on the survivor."));
		return;
	}

	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ANWSCharacter::Move);
	}

	if (LookAction)
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ANWSCharacter::Look);
	}

	if (MouseLookAction)
	{
		EnhancedInput->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ANWSCharacter::Look);
	}

	// Jump is intentionally not bound. Shift sprints, and the mouse wheel zooms.
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ANWSCharacter::StartSprint);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ANWSCharacter::StopSprint);
	PlayerInputComponent->BindKey(EKeys::RightShift, IE_Pressed, this, &ANWSCharacter::StartSprint);
	PlayerInputComponent->BindKey(EKeys::RightShift, IE_Released, this, &ANWSCharacter::StopSprint);
	PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ANWSCharacter::ZoomIn);
	PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ANWSCharacter::ZoomOut);
	// Multiplayer combat / ability inputs (ignored by survivors and spectators on the server).
	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ANWSCharacter::AttackPressed);
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ANWSCharacter::ShadowTogglePressed);
}

void ANWSCharacter::Move(const FInputActionValue& Value)
{
	if (Controller == nullptr)
	{
		return;
	}

	const FVector2D MovementVector = Value.Get<FVector2D>();
	if (bIsDead || bIsStunned)
	{
		return;
	}
	if (bIsEmoting && !MovementVector.IsNearlyZero(0.1f))
	{
		StopEmote();
	}
	const FRotator ControlRotation = Controller->GetControlRotation();
	const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDirection, MovementVector.Y);
	AddMovementInput(RightDirection, MovementVector.X);
}

void ANWSCharacter::Look(const FInputActionValue& Value)
{
	if (Controller == nullptr)
	{
		return;
	}

	const FVector2D LookVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookVector.X);
	AddControllerPitchInput(LookVector.Y);
}

void ANWSCharacter::StartSprint()
{
	if (bIsSprinting)
	{
		return;
	}

	bIsSprinting = true;
	UpdateMovementSpeed();
}

void ANWSCharacter::StopSprint()
{
	if (!bIsSprinting)
	{
		return;
	}

	bIsSprinting = false;
	UpdateMovementSpeed();
}

void ANWSCharacter::ZoomIn()
{
	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = FMath::Clamp(
			CameraBoom->TargetArmLength - CameraZoomStep, MinCameraBoomLength, MaxCameraBoomLength);
	}
}

void ANWSCharacter::ZoomOut()
{
	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = FMath::Clamp(
			CameraBoom->TargetArmLength + CameraZoomStep, MinCameraBoomLength, MaxCameraBoomLength);
	}
}

void ANWSCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	if (bIsDead)
	{
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	if (bIsKiller && IsLocallyControlled() && Now >= 2.f && Now >= DevNextAutoAttackTime
		&& FParse::Param(FCommandLine::Get(), TEXT("NWSAutoAttack")))
	{
		DevNextAutoAttackTime = Now + 1.15f;
		AttackPressed();
	}

	if (!bIsKiller && IsLocallyControlled())
	{
		// Survivors report their camera aim to the server so Sarmat's shadow mode
		// can tell whether somebody is looking at him.
		if (Now - LastAimReportTime >= 0.1f)
		{
			LastAimReportTime = Now;
			if (AController* CurrentController = GetController())
			{
				ServerReportAim(CurrentController->GetControlRotation().Vector());
			}
		}
	}

	if (HasAuthority() && bIsKiller)
	{
		if (bInShadowMode && NWSShadow::IsInLight(GetActorLocation()))
		{
			ForceExitShadowWithStun();
		}

		if (Now - LastWatchCheckTime >= 0.2f)
		{
			LastWatchCheckTime = Now;
			const bool bWatchedNow = IsBeingWatchedBySurvivor();
			if (bBeingWatched != bWatchedNow)
			{
				bBeingWatched = bWatchedNow;
			}
		}
	}

	const float GroundSpeed = Movement->Velocity.Size2D();
	const bool bAttackWasActive = bIsAttacking;
	if (bIsKiller && bIsAttacking && Now >= AttackAnimationEndTime)
	{
		bIsAttacking = false;
	}

	if (bIsKiller && !bIsEmoting && !bIsAttacking)
	{
		const bool bMoving = Movement->IsMovingOnGround() && GroundSpeed > 60.f;
		if (bAttackWasActive)
		{
			// The attack clip is non-looping. Make the next frame switch back to
			// Idle or Walk even if that means changing bKillerWalking first.
			bKillerWalking = !bMoving;
		}
		if (bMoving != bKillerWalking)
		{
			bKillerWalking = bMoving;
			UAnimSequence* Animation = bMoving ? SarmatWalkAnimation.Get() : SarmatIdleAnimation.Get();
			if (Animation)
			{
				GetMesh()->PlayAnimation(Animation, true);
			}
		}
		if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
		{
			SingleNode->SetPlayRate(bMoving ? FMath::Clamp(GroundSpeed / 150.f, 0.8f, 3.5f) : 1.f);
		}
	}
	else if (bIsVarya)
	{
		const bool bMoving = Movement->IsMovingOnGround() && GroundSpeed > 60.f;
		if (bMoving != bVaryaWalking)
		{
			bVaryaWalking = bMoving;
			UAnimSequence* Animation = bMoving ? VaryaWalkAnimation.Get() : VaryaIdleAnimation.Get();
			if (Animation)
			{
				GetMesh()->PlayAnimation(Animation, true);
			}
		}
		if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
		{
			SingleNode->SetPlayRate(bMoving ? FMath::Clamp(GroundSpeed / 165.f, 0.8f, 2.6f) : 1.f);
		}
	}

	if (!bIsEmoting && Movement->IsMovingOnGround() && GroundSpeed > 60.f)
	{
		const float StepDistance = bIsKiller ? 78.f : (bIsSprinting ? 265.f : 210.f);
		FootstepDistance += GroundSpeed * DeltaSeconds;

		if (FootstepDistance >= StepDistance)
		{
			FootstepDistance = FMath::Fmod(FootstepDistance, StepDistance);
			PlayFootstep();
		}
	}
	else
	{
		FootstepDistance = 0.f;
	}
}

void ANWSCharacter::PlayFootstep()
{
	if (FootstepSounds.Num() == 0)
	{
		return;
	}

	USoundBase* Sound = FootstepSounds[FMath::RandRange(0, FootstepSounds.Num() - 1)];
	const float Volume = bIsKiller ? 0.68f : (bIsSprinting ? 0.68f : 0.52f);
	const float Pitch = bIsKiller
		? FMath::FRandRange(0.70f, 0.84f)
		: FMath::FRandRange(0.92f, 1.08f);
	const FVector FootLocation = GetActorLocation() - FVector(0.f, 0.f, 88.f);

	UGameplayStatics::PlaySoundAtLocation(
		this, Sound, FootLocation, FRotator::ZeroRotator, Volume, Pitch);
}

bool ANWSCharacter::IsSlowed() const
{
	return !bIsKiller && !bIsDead && Health > 0 && Health <= NWSShadow::LowHealthThreshold;
}

bool ANWSCharacter::IsInShadowLight() const
{
	return NWSShadow::IsInLight(GetActorLocation());
}

void ANWSCharacter::UpdateMovementSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	float Speed = bIsSprinting ? SprintSpeed : WalkSpeed;
	if (bIsKiller && bInShadowMode)
	{
		Speed *= NWSShadow::ShadowSpeedMultiplier;
	}
	if (IsSlowed())
	{
		Speed *= NWSShadow::LowHealthSpeedMultiplier;
	}
	if (bIsDead || bIsStunned)
	{
		Speed = 0.f;
	}
	Movement->MaxWalkSpeed = Speed;
}

void ANWSCharacter::UpdateShadowVisuals()
{
	// In shadow mode Sarmat is invisible to everyone except the player controlling him.
	const bool bHideFromThisMachine = bIsKiller && bInShadowMode && !IsLocallyControlled();
	const bool bBodyVisible = !bIsDead && !bHideFromThisMachine;
	if (GetMesh())
	{
		GetMesh()->SetVisibility(bBodyVisible, true);
	}
	if (KnifeMesh)
	{
		KnifeMesh->SetVisibility(bIsKiller && !bIsDead && !bHideFromThisMachine);
	}
}

void ANWSCharacter::AttackPressed()
{
	if (!IsLocallyControlled() || !bIsKiller || bIsDead)
	{
		return;
	}
	if (bIsEmoting)
	{
		StopEmote();
	}
	ServerKillerAttack();
}

void ANWSCharacter::PlayKnifeAttackAnimation()
{
	if (!bIsKiller || bIsDead || !SarmatAttackAnimation || !GetMesh() || !GetWorld())
	{
		return;
	}

	if (bIsEmoting)
	{
		bIsEmoting = false;
		CurrentEmote.Reset();
	}
	bIsAttacking = true;
	bKillerWalking = false;
	AttackAnimationEndTime = GetWorld()->GetTimeSeconds() + SarmatAttackAnimation->GetPlayLength();
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->PlayAnimation(SarmatAttackAnimation, false);
	if (UAnimSingleNodeInstance* SingleNode = GetMesh()->GetSingleNodeInstance())
	{
		SingleNode->SetPlayRate(1.f);
	}
}

void ANWSCharacter::MulticastKnifeAttack_Implementation()
{
	PlayKnifeAttackAnimation();
}

void ANWSCharacter::ShadowTogglePressed()
{
	if (IsLocallyControlled() && bIsKiller && !bIsDead)
	{
		ServerToggleShadow();
	}
}

void ANWSCharacter::ServerKillerAttack_Implementation()
{
	if (!HasAuthority() || !bIsKiller || bIsDead || bIsStunned || bInShadowMode || !GetWorld())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAttackTime < NWSShadow::KnifeCooldown)
	{
		return;
	}
	LastAttackTime = Now;
	MulticastKnifeAttack();

	const FVector AimDirection = GetControlRotation().Vector();
	ANWSCharacter* BestTarget = nullptr;
	float BestDistanceSq = FMath::Square(NWSShadow::KnifeRange);

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ANWSCharacter* Target = PlayerController ? Cast<ANWSCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!Target || Target == this || Target->IsKiller() || Target->IsDead())
		{
			continue;
		}

		const FVector Delta = Target->GetActorLocation() - GetActorLocation();
		const float DistanceSq = Delta.SizeSquared();
		if (DistanceSq > BestDistanceSq || DistanceSq < 1.f)
		{
			continue;
		}
		if (FVector::DotProduct(AimDirection, Delta.GetSafeNormal()) < NWSShadow::KnifeAimDot)
		{
			continue;
		}

		const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 28.f);
		const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 28.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NWSKnifeTrace), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)
			&& Hit.GetActor() != Target)
		{
			continue;
		}

		BestDistanceSq = DistanceSq;
		BestTarget = Target;
	}

	if (BestTarget)
	{
		BestTarget->ApplyKnifeHit(this);
	}
	else
	{
		UE_LOG(LogNWS, Verbose, TEXT("NWS NET: Knife attack missed (no target in range/aim)."));
	}
}

void ANWSCharacter::ApplyKnifeHit(ANWSCharacter* Attacker)
{
	if (!HasAuthority() || bIsKiller || bIsDead)
	{
		return;
	}

	Health = FMath::Max(0, Health - 1);
	if (Health <= 0)
	{
		bIsDead = true;
		ApplyDeadState();
	}
	else
	{
		OnRep_Health();
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Knife hit on %s -> health %d/15%s."),
		*GetName(), Health, IsSlowed() ? TEXT(" (SLOWED)") : TEXT(""));
}

bool ANWSCharacter::IsBeingWatchedBySurvivor() const
{
	if (!GetWorld())
	{
		return false;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		ANWSCharacter* Survivor = PlayerController ? Cast<ANWSCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!Survivor || Survivor == this || Survivor->IsKiller() || Survivor->IsDead())
		{
			continue;
		}

		const FVector Eye = Survivor->GetActorLocation() + FVector(0.f, 0.f, 55.f);
		const FVector Target = GetActorLocation() + FVector(0.f, 0.f, 20.f);
		const FVector Delta = Target - Eye;
		const float Distance = Delta.Size();
		if (Distance > NWSShadow::WatchRange || Distance < 1.f)
		{
			continue;
		}

		FVector Aim = Survivor->ServerAimDirection;
		if (Aim.IsNearlyZero())
		{
			Aim = Survivor->GetActorForwardVector();
		}
		if (FVector::DotProduct(Aim.GetSafeNormal(), Delta / Distance) < NWSShadow::WatchAimDot)
		{
			continue;
		}

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NWSWatchTrace), false, Survivor);
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Params);
		if (!bBlocked || Hit.GetActor() == this)
		{
			return true;
		}
	}
	return false;
}

void ANWSCharacter::ServerReportAim_Implementation(FVector AimDirection)
{
	ServerAimDirection = AimDirection.GetSafeNormal();
}

void ANWSCharacter::ServerToggleShadow_Implementation()
{
	if (!HasAuthority() || !bIsKiller || bIsDead || bIsStunned)
	{
		return;
	}

	const bool bInLight = NWSShadow::IsInLight(GetActorLocation());
	if (bInShadowMode)
	{
		if (bInLight)
		{
			ForceExitShadowWithStun();
			return;
		}
		if (IsBeingWatchedBySurvivor())
		{
			bBeingWatched = true;
			UE_LOG(LogNWS, Log, TEXT("NWS NET: Shadow exit blocked \u2014 a survivor is looking at Sarmat."));
			return;
		}
		SetShadowModeServer(false);
	}
	else
	{
		if (bInLight)
		{
			UE_LOG(LogNWS, Log, TEXT("NWS NET: Shadow entry blocked \u2014 Sarmat is in a lit area."));
			return;
		}
		if (IsBeingWatchedBySurvivor())
		{
			bBeingWatched = true;
			UE_LOG(LogNWS, Log, TEXT("NWS NET: Shadow entry blocked \u2014 a survivor is looking at Sarmat."));
			return;
		}
		if (bIsEmoting)
		{
			StopEmote();
		}
		SetShadowModeServer(true);
	}
}

void ANWSCharacter::SetShadowModeServer(bool bEnable)
{
	if (!HasAuthority())
	{
		return;
	}
	bInShadowMode = bEnable;
	OnRep_ShadowMode();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Sarmat shadow mode %s."), bEnable ? TEXT("ON") : TEXT("OFF"));
}

void ANWSCharacter::ForceExitShadowWithStun()
{
	if (!HasAuthority() || !bInShadowMode)
	{
		return;
	}

	bInShadowMode = false;
	bIsStunned = true;
	OnRep_ShadowMode();
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
	OnRep_Stunned();

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Sarmat entered a lit area in shadow mode \u2014 forced exit, 2 second stun."));
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ShadowStunTimerHandle, FTimerDelegate::CreateUObject(this, &ANWSCharacter::EndShadowStun), NWSShadow::StunSeconds, false);
	}
}

void ANWSCharacter::EndShadowStun()
{
	if (!HasAuthority() || !bIsStunned)
	{
		return;
	}
	bIsStunned = false;
	OnRep_Stunned();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Sarmat shadow stun ended."));
}

void ANWSCharacter::ApplyDeadState()
{
	bIsEmoting = false;
	CurrentEmote.Reset();
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	SetActorEnableCollision(false);
	UpdateMovementSpeed();
	UpdateShadowVisuals();
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Survivor %s is dead."), *GetName());
}

void ANWSCharacter::OnRep_Health()
{
	UpdateMovementSpeed();
}

void ANWSCharacter::OnRep_ShadowMode()
{
	UpdateMovementSpeed();
	UpdateShadowVisuals();
}

void ANWSCharacter::OnRep_Stunned()
{
	if (bIsStunned)
	{
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	UpdateMovementSpeed();
}

void ANWSCharacter::OnRep_Dead()
{
	if (bIsDead)
	{
		ApplyDeadState();
	}
}
