#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NWSPartPickup.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/** A glowing generator part lying on the arena floor. Collected with E by a living survivor. */
UCLASS()
class NWS_API ANWSPartPickup : public AActor
{
	GENERATED_BODY()

public:
	ANWSPartPickup();
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Glow;
};
