#include "NWSPhonePanel.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "NWSMultiplayerGameState.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UStaticMeshComponent* MakePanelMesh(
		AActor* Owner,
		USceneComponent* Parent,
		const FName& Name,
		UStaticMesh* Mesh,
		UMaterialInterface* Material,
		const FVector& RelativeLocation,
		const FVector& Scale)
	{
		UStaticMeshComponent* Component = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetStaticMesh(Mesh);
		if (Material)
		{
			Component->SetMaterial(0, Material);
		}
		Component->SetRelativeLocation(RelativeLocation);
		Component->SetRelativeScale3D(Scale);
		return Component;
	}
}

ANWSPhonePanel::ANWSPhonePanel()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(true);
	SetReplicateMovement(false);
	bAlwaysRelevant = true;
	SetCanBeDamaged(false);

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = RootScene;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* DarkMetal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Materials/M_NWS_DarkMetal.M_NWS_DarkMetal"));
	UMaterialInterface* RedGlow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Materials/M_NWS_RedGlow.M_NWS_RedGlow"));
	UMaterialInterface* ColdGlow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NWS/Materials/M_NWS_ColdGlow.M_NWS_ColdGlow"));

	Stand = MakePanelMesh(this, RootScene, TEXT("Stand"), Cylinder, DarkMetal,
		FVector(0.f, 0.f, 32.f), FVector(0.10f, 0.10f, 0.64f));
	Body = MakePanelMesh(this, RootScene, TEXT("Body"), Cube, DarkMetal,
		FVector(0.f, 0.f, 130.f), FVector(0.78f, 0.26f, 0.96f));
	RedFace = MakePanelMesh(this, RootScene, TEXT("RedFace"), Cube, RedGlow,
		FVector(0.f, -14.f, 150.f), FVector(0.52f, 0.035f, 0.36f));
	GreenFace = MakePanelMesh(this, RootScene, TEXT("GreenFace"), Cube, ColdGlow,
		FVector(0.f, -14.f, 150.f), FVector(0.52f, 0.035f, 0.36f));
	GreenFace->SetVisibility(false);

	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(RootScene);
	Beacon->SetMobility(EComponentMobility::Movable);
	Beacon->SetRelativeLocation(FVector(0.f, -40.f, 215.f));
	Beacon->SetIntensityUnits(ELightUnits::Candelas);
	Beacon->SetIntensity(380.f);
	Beacon->SetAttenuationRadius(1500.f);
	Beacon->SetLightColor(FLinearColor(1.f, 0.10f, 0.05f), false);
	Beacon->SetCastShadows(false);
}

void ANWSPhonePanel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!GetWorld())
	{
		return;
	}

	const ANWSMultiplayerGameState* State = GetWorld()->GetGameState<ANWSMultiplayerGameState>();
	const bool bRepaired = State && State->bPanelRepaired;
	if (RedFace)
	{
		RedFace->SetVisibility(!bRepaired, true);
	}
	if (GreenFace)
	{
		GreenFace->SetVisibility(bRepaired, true);
	}
	if (Beacon)
	{
		Beacon->SetLightColor(bRepaired
			? FLinearColor(0.30f, 0.90f, 0.55f)
			: FLinearColor(1.f, 0.10f, 0.05f), false);
	}
}
