#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnatomyPartActor.generated.h"

class UMedXRGrabbableComponent;
class UMedXRSnapTargetComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * One loose anatomy part. Spawned by AAnatomyAssemblyActor; not placed by hand.
 * Owns: its mesh and grabbable. Must not: score itself (the assembly listens to the grabbable).
 */
UCLASS(NotPlaceable)
class MEDXRANATOMY_API AAnatomyPartActor : public AActor
{
	GENERATED_BODY()

public:
	AAnatomyPartActor();

	void Init(UStaticMesh* Mesh, const FText& InLabel, UMedXRSnapTargetComponent* Target, int32 InPartIndex, UMaterialInterface* OverrideMaterial);

	UMedXRGrabbableComponent* GetGrabbable() const { return Grabbable; }
	UStaticMeshComponent* GetMeshComponent() const { return MeshComponent; }

	/** Index into the assembly definition's Parts (also what saved progress stores). */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	int32 GetPartIndex() const { return PartIndex; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	FText GetLabel() const { return Label; }

private:
	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRGrabbableComponent> Grabbable;

	UPROPERTY(VisibleInstanceOnly, Category = "MedXR")
	FText Label;

	UPROPERTY(VisibleInstanceOnly, Category = "MedXR")
	int32 PartIndex = INDEX_NONE;
};
