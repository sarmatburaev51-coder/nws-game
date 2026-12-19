#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NWSPhonePanel.generated.h"

class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * The telephone switchboard: one of the survivors' interaction points.
 * Visual state (signal colour) follows the replicated match state.
 */
UCLASS()
class NWS_API ANWSPhonePanel : public AActor
{
	GENERATED_BODY()

public:
	ANWSPhonePanel();
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Stand;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> RedFace;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> GreenFace;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Beacon;
};
