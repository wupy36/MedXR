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

	/**
	 * A held part this close to its target is "Near" (amber ring), and a failed release inside it counts as a miss.
	 * 3 x the design system's xr-snap-radius (3 cm). Measured assembly-local, like the snap tolerances.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ClampMin = "0.5", Units = "cm"))
	float NearRadiusCm = 9.f;

	/** How long a part shows "Wrong" after a missed placement. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ClampMin = "0.1", Units = "s"))
	float WrongSeconds = 1.5f;

	/** How long a Practice-mode hint shows the ghost targets. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ClampMin = "0.5", Units = "s"))
	float HintSeconds = 4.f;
};
