#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MedXRSettings.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Global interaction tunables (Project Settings > Plugins > MedXR Core).
 * Owns: every number the interaction layer would otherwise hard-code.
 * Must not: hold per-station data (that lives in station DataAssets).
 * Threading: read on the game thread via GetDefault<UMedXRSettings>().
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MedXR Core"))
class MEDXRCORE_API UMedXRSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// ---- Hover / select ----
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0.5", Units = "cm"))
	float HoverRadiusCm = 6.f;

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0.1", Units = "cm"))
	float PokeRadiusCm = 2.f;

	/** Grab engages above this value (0..1) and releases below SelectReleaseThreshold (hysteresis). */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", ClampMax = "1"))
	float SelectPressThreshold = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", ClampMax = "1"))
	float SelectReleaseThreshold = 0.4f;

	/** When true, a tracked hand wins over a controller for that side each frame. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bPreferHandTracking = true;

	// ---- Precision mode ----
	UPROPERTY(Config, EditAnywhere, Category = "Precision", meta = (ClampMin = "0.05", ClampMax = "1"))
	float PrecisionMotionScale = 0.25f;

	/** One Euro filter, position channel. Units: cm and cm/s. Tune on device. */
	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroMinCutoff = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroBeta = 0.02f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroDCutoff = 1.0f;

	/** One Euro filter, rotation channel. Speed is measured in deg/s. */
	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroRotMinCutoff = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroRotBeta = 0.004f;

	// ---- Haptics ----
	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticGrabAmplitude = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (Units = "s"))
	float HapticGrabDuration = 0.06f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticTickAmplitude = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (Units = "s"))
	float HapticTickDuration = 0.015f;

	// ---- Enhanced Input assets (created by Content/Python/medxr_bootstrap.py) ----
	// OpenXR builds its action sets from mapping contexts listed in Enhanced Input's Default Mapping Contexts
	// at session start, so these must be assets. If they are missing, the controller source falls back to raw keys.
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputMappingContext> HandsMappingContext;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> SelectLeftAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> SelectRightAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> GripLeftAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> GripRightAction;
};
