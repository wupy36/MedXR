#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VentScenarioDefinition.generated.h"

UENUM(BlueprintType)
enum class EVentScenarioEventType : uint8
{
	SetCompliance      UMETA(ToolTip = "Value = new compliance, mL/cmH2O"),
	SetResistance      UMETA(ToolTip = "Value = new resistance, cmH2O/(L/s)"),
	SetLeakFraction    UMETA(ToolTip = "Value = 0..1 of inspiratory flow lost"),
	DisconnectCircuit  UMETA(ToolTip = "Pops the breathing circuit off the ventilator"),
	SetSpontaneousRate UMETA(ToolTip = "Value = the patient's own breathing rate, b/min (0 = none). Uses 5 cmH2O effort if none is set"),
	SetPatientEffort   UMETA(ToolTip = "Value = peak inspiratory muscle pressure, cmH2O (0 = none)"),
};

UENUM(BlueprintType)
enum class EVentLearnerAction : uint8
{
	None,
	IncreaseTidalVolume,
	DecreaseTidalVolume,
	IncreaseInspPressure,
	DecreaseInspPressure,
	IncreasePEEP,
	DecreasePEEP,
	IncreaseRate,
	DecreaseRate,
	SwitchMode,
	ReconnectCircuit,
	IncreaseOxygen,
	DecreaseOxygen,
};

USTRUCT(BlueprintType)
struct FVentScenarioEvent
{
	GENERATED_BODY()

	/** Seconds after the scenario starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", Units = "s"))
	float TimeSeconds = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EVentScenarioEventType Type = EVentScenarioEventType::SetCompliance;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	float Value = 20.f;

	/** Shown to the facilitator / written to the session log. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FText Description;

	/** Any of these counts as a correct learner response. Empty = no response expected. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	TArray<EVentLearnerAction> AcceptableResponses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "1", Units = "s"))
	float ResponseWindowSeconds = 45.f;
};

/**
 * A timed ventilator scenario: initial lung parameters, then events the learner must respond to.
 * Authored by educators; the controller runs it on simulation time.
 */
UCLASS(BlueprintType)
class MEDXRVENTILATOR_API UVentScenarioDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (MultiLine = true))
	FText Briefing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Patient", meta = (ClampMin = "1"))
	float InitialCompliance_mL_per_cmH2O = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Patient", meta = (ClampMin = "0.1"))
	float InitialResistance_cmH2O_per_L_s = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	TArray<FVentScenarioEvent> Events;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("VentScenario"), GetFName()); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
