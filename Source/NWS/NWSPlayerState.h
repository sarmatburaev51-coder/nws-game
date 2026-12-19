#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "NWSPlayerState.generated.h"

/** Replicated per-player state. In a multiplayer match RoleId is assigned by the server. */
UCLASS()
class NWS_API ANWSPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ANWSPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	FString RoleId;

	UPROPERTY(Replicated)
	bool bIsHost = false;

	bool IsKiller() const;
};
