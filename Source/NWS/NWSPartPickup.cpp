#include "NWSPartPickup.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ANWSPartPickup::ANWSPartPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(true);
	SetReplicateMovement(false);
	bAlwaysRelevant = true;
	SetCanBeDamaged(false);

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = RootScene;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PartMesh"));
	Mesh->SetupAttachment(RootScene);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Mesh->SetRelativeScale3D(FVector(0.32f, 0.24f, 0.30f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> MeshFinder(
		TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (MeshFinder.Succeeded())
	{
		Mesh->SetStaticMesh(MeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(
		TEXT("/Game/NWS/Materials/M_NWS_ColdGlow.M_NWS_ColdGlow"));
	if (GlowFinder.Succeeded())
	{
		Mesh->SetMaterial(0, GlowFinder.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootScene);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(90.f);
	Glow->SetAttenuationRadius(520.f);
	Glow->SetLightColor(FLinearColor(0.30f, 0.78f, 1.0f), false);
	Glow->SetCastShadows(false);
}

void ANWSPartPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Mesh || !GetWorld())
	{
		return;
	}

	const float Time = GetWorld()->GetTimeSeconds();
	const float Phase = (GetActorLocation().X + GetActorLocation().Y) * 0.0013f;
	const float Bob = FMath::Sin(Time * 2.1f + Phase) * 7.f;
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 72.f + Bob));
	Mesh->SetRelativeRotation(FRotator(12.f * FMath::Sin(Time * 1.4f + Phase), Time * 55.f + Phase * 40.f, 0.f));
}
