#include "AnatomyPartActor.h"

#include "Components/StaticMeshComponent.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "Materials/MaterialInterface.h"

AAnatomyPartActor::AAnatomyPartActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCastShadow(false); // Quest budget: no dynamic shadows on parts
	SetRootComponent(MeshComponent);

	Grabbable = CreateDefaultSubobject<UMedXRGrabbableComponent>(TEXT("Grabbable"));
	Grabbable->Priority = 1; // beats the assembly handle when both overlap the hand
	Grabbable->bLockWhenSnapped = true;
}

void AAnatomyPartActor::Init(UStaticMesh* Mesh, const FText& InLabel, UMedXRSnapTargetComponent* Target, int32 InPartIndex, UMaterialInterface* OverrideMaterial)
{
	Label = InLabel;
	PartIndex = InPartIndex;
	MeshComponent->SetStaticMesh(Mesh);
	if (OverrideMaterial)
	{
		for (int32 i = 0; i < MeshComponent->GetNumMaterials(); ++i)
		{
			MeshComponent->SetMaterial(i, OverrideMaterial);
		}
	}
	Grabbable->SetUpdatedPrimitive(MeshComponent);
	Grabbable->SnapTarget = Target;
#if WITH_EDITOR
	SetActorLabel(InLabel.ToString());
#endif
}
