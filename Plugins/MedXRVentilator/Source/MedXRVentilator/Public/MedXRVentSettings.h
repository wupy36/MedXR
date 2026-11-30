#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MedXRVentSettings.generated.h"

/** A dial's physical range and step. */
USTRUCT(BlueprintType)
struct FMedXRDialRange
{
	GENERATED_BODY()

	FMedXRDialRange() = default;
	FMedXRDialRange(float InMin, float InMax, float InStep) : Min(InMin), Max(InMax), Step(InStep) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR")
	float Min = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR")
	float Max = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR", meta = (ClampMin = "0.001"))
	float Step = 0.1f;

	int32 GetDetents() const { return FMath::Max(1, FMath::RoundToInt((Max - Min) / FMath::Max(Step, 0.001f))); }
	FVector2D AsRange() const { return FVector2D(Min, Max); }
};

/**
 * Ventilator station tunables (Project Settings > Plugins > MedXR Ventilator).
 * Alarm limits here are training defaults, not clinical recommendations.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MedXR Ventilator"))
class MEDXRVENTILATOR_API UMedXRVentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "20", ClampMax = "1000", Units = "Hz"))
	float SimHz = 100.f;

	/** Seconds of history kept for the waveform display. */
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "1", ClampMax = "30", Units = "s"))
	float BufferSeconds = 6.f;

	UPROPERTY(Config, EditAnywhere, Category = "Display", meta = (ClampMin = "5", ClampMax = "90", Units = "Hz"))
	float ScreenRedrawHz = 30.f;

	// ---- Alarms ----
	UPROPERTY(Config, EditAnywhere, Category = "Alarms")
	float LowPeakPressure_cmH2O = 10.f;

	UPROPERTY(Config, EditAnywhere, Category = "Alarms")
	float HighPeakPressure_cmH2O = 40.f;

	UPROPERTY(Config, EditAnywhere, Category = "Alarms", meta = (ClampMin = "0", ClampMax = "1"))
	float LowExhaledVtFraction = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Alarms")
	float LowExhaledVtAbsolute_mL = 150.f;

	UPROPERTY(Config, EditAnywhere, Category = "Alarms")
	float DisconnectPressure_cmH2O = 2.f;

	// ---- Dials ----
	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange TidalVolumeRange = { 200.f, 800.f, 10.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange InspPressureRange = { 5.f, 35.f, 1.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange PEEPRange = { 0.f, 20.f, 1.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange RespRateRange = { 6.f, 35.f, 1.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange PressureSupportRange = { 0.f, 35.f, 1.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange OxygenRange = { 21.f, 100.f, 1.f };

	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange InspTimeRange = { 0.3f, 3.f, 0.1f };

	/** Flow trigger, l/min. */
	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange FlowTriggerRange = { 0.5f, 15.f, 0.5f };

	/** Expiratory trigger sensitivity, % of peak inspiratory flow. */
	UPROPERTY(Config, EditAnywhere, Category = "Dials")
	FMedXRDialRange ETSRange = { 5.f, 70.f, 5.f };
};
