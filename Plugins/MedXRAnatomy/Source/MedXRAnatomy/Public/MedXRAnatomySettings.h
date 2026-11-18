#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MedXRAnatomySettings.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;

/**
 * Anatomy station content references and tunables (Project Settings > Plugins > MedXR Anatomy).
 * The referenced assets are created by Content/Python/medxr_bootstrap.py.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MedXR Anatomy"))
class MEDXRANATOMY_API UMedXRAnatomySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Unlit translucent fresnel material for ghost targets (one translucent layer only). */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> GhostMaterial;

	/** Masked material that reads the clip plane from ClipPlaneCollection. Applied to anatomy parts only, never the room. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> PartMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Clipping")
	TSoftObjectPtr<UMaterialParameterCollection> ClipPlaneCollection;

	UPROPERTY(Config, EditAnywhere, Category = "Clipping")
	FName PlanePointParam = TEXT("PlanePoint");

	UPROPERTY(Config, EditAnywhere, Category = "Clipping")
	FName PlaneNormalParam = TEXT("PlaneNormal");

	/** Max random yaw applied to scattered parts. Must be reachable with the rotation tolerance and a wrist turn. */
	UPROPERTY(Config, EditAnywhere, Category = "Layout", meta = (Units = "deg"))
	float ScatterMaxYawDeg = 40.f;
};
