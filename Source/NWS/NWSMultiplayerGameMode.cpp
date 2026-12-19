#include "NWSMultiplayerGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NWS.h"
#include "NWSCharacter.h"
#include "NWSMultiplayerGameState.h"
#include "NWSPlayerController.h"
#include "NWSPlayerState.h"
#include "NWSNetworkSubsystem.h"
#include "NWSPhonePanel.h"
#include "NWSPartPickup.h"

ANWSMultiplayerGameMode::ANWSMultiplayerGameMode()
{
	PlayerControllerClass = ANWSPlayerController::StaticClass();
	PlayerStateClass = ANWSPlayerState::StaticClass();
	GameStateClass = ANWSMultiplayerGameState::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	bStartPlayersAsSpectators = false;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ANWSMultiplayerGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	UNWSNetworkSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNWSNetworkSubsystem>() : nullptr;
	ExpectedPlayers = Net ? FMath::Clamp(Net->GetExpectedPlayers(), 2, 8) : 2;
	MatchLoadTime = GetWorld()->GetTimeSeconds();
	LastWaitingLogTime = 0.0;

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Multiplayer gameplay mode started. Waiting for %d player(s)."), ExpectedPlayers);

	GetWorld()->GetTimerManager().SetTimer(
		ReadinessTimerHandle, FTimerDelegate::CreateUObject(this, &ANWSMultiplayerGameMode::CheckReadyToAssign), 0.25f, true, 0.f);
}

void ANWSMultiplayerGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (!HasAuthority() || !NewPlayer)
	{
		return;
	}

	ANWSPlayerState* PlayerState = NewPlayer->GetPlayerState<ANWSPlayerState>();
	if (PlayerState && (NewPlayer->GetNetConnection() == nullptr || NewPlayer->IsLocalController()))
	{
		PlayerState->bIsHost = true;
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: Gameplay login %s (players=%d)."),
		PlayerState ? *PlayerState->GetPlayerName() : TEXT("?"),
		GetGameState<ANWSMultiplayerGameState>() ? GetGameState<ANWSMultiplayerGameState>()->PlayerArray.Num() : 0);

	if (bRolesAssigned)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Refusing late join after roles were assigned."));
		NewPlayer->ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("\u041C\u0410\u0422\u0427 \u0423\u0416\u0415 \u041D\u0410\u0427\u0410\u041B\u0421\u042F")));
		NewPlayer->Destroy();
	}
}

void ANWSMultiplayerGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Pawns and roles are spawned centrally by StartMatchSetup() once all lobby
	// players have reconnected after travel.
}

void ANWSMultiplayerGameMode::CheckReadyToAssign()
{
	if (!HasAuthority() || bRolesAssigned || !GetWorld())
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!State)
	{
		return;
	}

	const int32 Connected = State->PlayerArray.Num();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Connected >= ExpectedPlayers)
	{
		UE_LOG(LogNWS, Log, TEXT("NWS NET: All %d expected player(s) connected."), Connected);
		StartMatchSetup();
		return;
	}

	if (Connected >= 2 && Now - MatchLoadTime >= 10.0)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Readiness timeout (%d/%d connected); starting with connected players."),
			Connected, ExpectedPlayers);
		StartMatchSetup();
		return;
	}

	if (Connected >= 2 && Now - LastWaitingLogTime >= 2.0)
	{
		LastWaitingLogTime = Now;
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Waiting for reconnects (%d/%d)..."), Connected, ExpectedPlayers);
	}
}

void ANWSMultiplayerGameMode::StartMatchSetup()
{
	if (!HasAuthority() || bRolesAssigned || !GetWorld())
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	TArray<ANWSPlayerController*> Controllers;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANWSPlayerController* PC = Cast<ANWSPlayerController>(It->Get()))
		{
			if (PC->GetPlayerState<ANWSPlayerState>())
			{
				Controllers.Add(PC);
			}
		}
	}

	if (Controllers.Num() < 2)
	{
		UE_LOG(LogNWS, Warning, TEXT("NWS NET: Cannot assign roles with fewer than two controllers."));
		return;
	}

	bRolesAssigned = true;
	GetWorld()->GetTimerManager().ClearTimer(ReadinessTimerHandle);

	if (State)
	{
		State->PartsCollected = 0;
		State->PartsLoaded = 0;
		State->bPanelRepaired = false;
		State->bPoliceCalled = false;
		State->bPoliceTimerActive = false;
		State->PoliceSecondsRemaining = 0;
		State->bMatchEnded = false;
		State->WinnerTeam.Reset();
		State->EndReason.Reset();
		State->TotalSurvivors = FMath::Max(0, Controllers.Num() - 1);
		State->AliveSurvivors = State->TotalSurvivors;
		State->PhonePanel = nullptr;
	}
	bPoliceTimerStarted = false;
	bMatchEnded = false;
	SpawnObjectiveActors();

	const int32 KillerIndex = FMath::RandRange(0, Controllers.Num() - 1);
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Assigning roles to %d players. Random killer index=%d."),
		Controllers.Num(), KillerIndex);

	for (int32 Index = 0; Index < Controllers.Num(); ++Index)
	{
		ANWSPlayerController* PC = Controllers[Index];
		ANWSPlayerState* PlayerState = PC->GetPlayerState<ANWSPlayerState>();
		if (!PlayerState)
		{
			continue;
		}

		const FString RoleId = Index == KillerIndex ? FString(TEXT("Killer")) : FString(TEXT("Survivor"));
		PlayerState->RoleId = RoleId;

		const FTransform SpawnTransform = GetPlayerSpawnTransform(Index);
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = PC;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ANWSCharacter* Character = GetWorld()->SpawnActor<ANWSCharacter>(
			ANWSCharacter::StaticClass(), SpawnTransform, SpawnParameters);
		if (!Character)
		{
			UE_LOG(LogNWS, Error, TEXT("NWS NET: Failed to spawn a multiplayer character for %s."), *PlayerState->GetPlayerName());
			continue;
		}

		PC->Possess(Character);
		PC->SetControlRotation(SpawnTransform.Rotator());
		Character->ApplyRole(RoleId, RoleId == TEXT("Killer") ? FString(TEXT("Sarmat")) : FString(TEXT("Alina")));
		PC->ClientBeginRoleReveal(RoleId);

		UE_LOG(LogNWS, Log, TEXT("NWS NET: Role '%s' assigned to %s; character spawned at %s."),
			*RoleId, *PlayerState->GetPlayerName(), *Character->GetActorLocation().ToString());
	}
}

FTransform ANWSMultiplayerGameMode::GetPlayerSpawnTransform(int32 PlayerIndex) const
{
	FTransform Base(FRotator::ZeroRotator, FVector(-1500.f, -500.f, 110.f));
	if (UWorld* World = GetWorld())
	{
		if (AActor* StartActor = UGameplayStatics::GetActorOfClass(World, APlayerStart::StaticClass()))
		{
			Base = StartActor->GetActorTransform();
		}
	}

	static const FVector2D Offsets[] = {
		FVector2D(0.f, 0.f),
		FVector2D(170.f, 0.f),
		FVector2D(-170.f, 0.f),
		FVector2D(0.f, 170.f),
		FVector2D(0.f, -170.f),
		FVector2D(120.f, 120.f),
		FVector2D(-120.f, -120.f),
		FVector2D(120.f, -120.f),
		FVector2D(-120.f, 120.f)
	};
	const FVector2D Offset = Offsets[FMath::Abs(PlayerIndex) % UE_ARRAY_COUNT(Offsets)];
	FVector Location = Base.GetLocation() + FVector(Offset.X, Offset.Y, 0.f);
	return FTransform(Base.GetRotation(), Location);
}

void ANWSMultiplayerGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority() || !bRolesAssigned || !GetWorld() || bMatchEnded)
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!State || State->bMatchEnded)
	{
		return;
	}

	int32 Alive = 0;
	int32 Total = 0;
	for (TActorIterator<ANWSCharacter> It(GetWorld()); It; ++It)
	{
		ANWSCharacter* Character = *It;
		if (!Character || Character->IsKiller())
		{
			continue;
		}
		++Total;
		if (!Character->IsDead())
		{
			++Alive;
		}
	}

	if (State->AliveSurvivors != Alive)
	{
		State->AliveSurvivors = Alive;
	}
	if (Total > 0 && State->TotalSurvivors != Total)
	{
		State->TotalSurvivors = Total;
	}

	if (Alive <= 0)
	{
		EndMatch(TEXT("Killer"), TEXT("eliminated"));
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (State->bPoliceCalled && !bPoliceTimerStarted)
	{
		bPoliceTimerStarted = true;
		PoliceEndTime = Now + 300.0;
		State->bPoliceTimerActive = true;
		State->PoliceSecondsRemaining = 300;
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Five-minute police countdown started (300 seconds)."));
	}

	if (bPoliceTimerStarted && State->bPoliceTimerActive)
	{
		const int32 Remaining = FMath::Max(0, FMath::CeilToInt(PoliceEndTime - Now));
		if (State->PoliceSecondsRemaining != Remaining)
		{
			State->PoliceSecondsRemaining = Remaining;
		}
		if (Now >= PoliceEndTime)
		{
			EndMatch(TEXT("Survivor"), TEXT("police"));
		}
	}
}

void ANWSMultiplayerGameMode::EndMatch(const FString& WinnerTeam, const FString& Reason)
{
	if (bMatchEnded || !HasAuthority() || !GetWorld())
	{
		return;
	}

	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!State || State->bMatchEnded)
	{
		return;
	}

	bMatchEnded = true;
	State->bMatchEnded = true;
	State->WinnerTeam = WinnerTeam;
	State->EndReason = Reason;
	State->bPoliceTimerActive = false;
	State->PoliceSecondsRemaining = 0;

	for (TActorIterator<ANWSCharacter> It(GetWorld()); It; ++It)
	{
		if (ANWSCharacter* Character = *It)
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
			}
		}
	}

	UE_LOG(LogNWS, Log, TEXT("NWS NET: MATCH ENDED. Winner=%s reason=%s aliveSurvivors=%d."),
		*WinnerTeam, *Reason, State->AliveSurvivors);
}

void ANWSMultiplayerGameMode::DebugExpirePoliceTimer()
{
	if (!HasAuthority() || !bPoliceTimerStarted || !GetWorld())
	{
		return;
	}
	PoliceEndTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogNWS, Log, TEXT("NWS DEV: Police countdown forced to expire on the next tick."));
}

bool ANWSMultiplayerGameMode::FindGroundSpot(const FVector2D& Point, FVector& OutLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Reject points inside solid buildings or ceilings.
	if (World->OverlapBlockingTestByChannel(
		FVector(Point.X, Point.Y, 330.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(46.f)))
	{
		return false;
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NWSGroundSpot), false);
	if (!World->LineTraceSingleByChannel(
		Hit, FVector(Point.X, Point.Y, 520.f), FVector(Point.X, Point.Y, -80.f), ECC_Visibility, Params))
	{
		return false;
	}
	if (Hit.ImpactNormal.Z < 0.75f || Hit.ImpactPoint.Z > 25.f || Hit.ImpactPoint.Z < -40.f)
	{
		return false;
	}

	// Keep room for a standing character around a part or the switchboard.
	if (World->OverlapBlockingTestByChannel(
		Hit.ImpactPoint + FVector(0.f, 0.f, 100.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 96.f)))
	{
		return false;
	}

	OutLocation = Hit.ImpactPoint;
	return true;
}

void ANWSMultiplayerGameMode::SpawnObjectiveActors()
{
	UWorld* World = GetWorld();
	ANWSMultiplayerGameState* State = GetGameState<ANWSMultiplayerGameState>();
	if (!World || !State)
	{
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// The switchboard is placed at the first clear ground spot near the courtyard centre.
	static const FVector2D PanelCandidates[] = {
		FVector2D(0.f, 0.f), FVector2D(360.f, 0.f), FVector2D(-360.f, 0.f),
		FVector2D(0.f, 360.f), FVector2D(0.f, -360.f), FVector2D(720.f, 0.f),
		FVector2D(-720.f, 0.f), FVector2D(0.f, 720.f), FVector2D(0.f, -720.f),
		FVector2D(1200.f, 300.f), FVector2D(-1200.f, 300.f), FVector2D(-600.f, -500.f)
	};
	FVector PanelLocation(-600.f, -500.f, 2.f);
	bool bPanelFound = false;
	for (const FVector2D& Candidate : PanelCandidates)
	{
		FVector Ground;
		if (FindGroundSpot(Candidate, Ground))
		{
			PanelLocation = Ground + FVector(0.f, 0.f, 2.f);
			bPanelFound = true;
			break;
		}
	}
	ANWSPhonePanel* Panel = World->SpawnActor<ANWSPhonePanel>(
		ANWSPhonePanel::StaticClass(), FTransform(FRotator::ZeroRotator, PanelLocation), SpawnParameters);
	State->PhonePanel = Panel;
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Phone panel spawned at %s (groundSpot=%d)."),
		*PanelLocation.ToString(), bPanelFound ? 1 : 0);

	// Build a pool of walkable ground spots for the six parts.
	TArray<FVector> SafeSpots;
	for (float X = -4300.f; X <= 4300.f; X += 410.f)
	{
		for (float Y = -4300.f; Y <= 4300.f; Y += 410.f)
		{
			if (FVector2D::Distance(FVector2D(X, Y), FVector2D(-1500.f, -500.f)) < 520.f)
			{
				continue;
			}
			if (FVector2D::Distance(FVector2D(X, Y), FVector2D(PanelLocation.X, PanelLocation.Y)) < 350.f)
			{
				continue;
			}
			FVector Ground;
			if (FindGroundSpot(FVector2D(X, Y), Ground))
			{
				SafeSpots.Add(Ground);
			}
		}
	}
	UE_LOG(LogNWS, Log, TEXT("NWS NET: Found %d safe floor spots for part placement."), SafeSpots.Num());

	for (int32 Index = SafeSpots.Num() - 1; Index > 0; --Index)
	{
		const int32 SwapIndex = FMath::RandRange(0, Index);
		SafeSpots.Swap(Index, SwapIndex);
	}

	TArray<FVector> Chosen;
	static const float MinDistances[] = { 950.f, 650.f, 420.f, 0.f };
	for (const float MinDistance : MinDistances)
	{
		for (const FVector& Candidate : SafeSpots)
		{
			if (Chosen.Contains(Candidate))
			{
				continue;
			}
			bool bFarEnough = true;
			for (const FVector& Existing : Chosen)
			{
				if (FVector2D::DistSquared(FVector2D(Candidate.X, Candidate.Y), FVector2D(Existing.X, Existing.Y))
					< MinDistance * MinDistance)
				{
					bFarEnough = false;
					break;
				}
			}
			if (bFarEnough)
			{
				Chosen.Add(Candidate);
				if (Chosen.Num() >= 6)
				{
					break;
				}
			}
		}
		if (Chosen.Num() >= 6)
		{
			break;
		}
	}

	for (int32 Index = 0; Index < Chosen.Num() && Index < 6; ++Index)
	{
		FVector Location = Chosen[Index] + FVector(0.f, 0.f, 2.f);
		ANWSPartPickup* Part = World->SpawnActor<ANWSPartPickup>(
			ANWSPartPickup::StaticClass(), FTransform(FRotator::ZeroRotator, Location), SpawnParameters);
		UE_LOG(LogNWS, Log, TEXT("NWS NET: Part %d spawned at %s (actor=%s)."),
			Index + 1, *Location.ToString(), Part ? *Part->GetName() : TEXT("FAILED"));
	}
	if (Chosen.Num() < 6)
	{
		UE_LOG(LogNWS, Error, TEXT("NWS NET: Only %d of 6 part spawn spots were found!"), Chosen.Num());
	}
}
