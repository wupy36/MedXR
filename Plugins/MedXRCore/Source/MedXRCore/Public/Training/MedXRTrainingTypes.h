#pragma once

#include "CoreMinimal.h"
#include "MedXRTrainingTypes.generated.h"

/** How a module is run. Chosen on the hub, carried across the level change by UMedXRTrainingSubsystem. */
UENUM(BlueprintType)
enum class EMedXRTrainingMode : uint8
{
	/** Step-by-step guidance, ghost targets visible, hints on. */
	Learn,
	/** No ghost targets; a Hint button is available. */
	Practice,
	/** No hints, timed and scored, results at the end. */
	Assess,
};

/** The line art drawn on a module's hub card. A shape, not a screenshot. */
UENUM(BlueprintType)
enum class EMedXRModuleArt : uint8
{
	None,
	Anatomy,
	Ventilator,
};

UENUM(BlueprintType)
enum class EMedXRHapticStrength : uint8
{
	Off,
	Low,
	Medium,
	High,
};

/** Comfort settings from the hub. Saved with progress. */
USTRUCT(BlueprintType)
struct MEDXRCORE_API FMedXRComfortSettings
{
	GENERATED_BODY()

	/** Seated play raises the view so a seated learner sees the scene at standing height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Comfort")
	bool bSeated = false;

	/** Stored for when locomotion is added; the current stations are reachable without turning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Comfort")
	bool bSnapTurn = true;

	/** Puts the wrist menu on the right wrist so the left hand presses it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Comfort")
	bool bLeftHanded = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Comfort")
	EMedXRHapticStrength Haptics = EMedXRHapticStrength::Medium;

	/** Multiplier applied to every haptic amplitude. */
	float GetHapticScale() const
	{
		switch (Haptics)
		{
		case EMedXRHapticStrength::Off:    return 0.f;
		case EMedXRHapticStrength::Low:    return 0.5f;
		case EMedXRHapticStrength::Medium: return 1.f;
		case EMedXRHapticStrength::High:   return 1.5f;
		}
		return 1.f;
	}

	bool operator==(const FMedXRComfortSettings& O) const
	{
		return bSeated == O.bSeated && bSnapTurn == O.bSnapTurn && bLeftHanded == O.bLeftHanded && Haptics == O.Haptics;
	}
};

/** Saved progress for one module. Drives the hub progress bars and Resume. */
USTRUCT(BlueprintType)
struct MEDXRCORE_API FMedXRModuleProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Progress")
	int32 StepsDone = 0;

	/** Anatomy: parts already placed, re-placed on Resume. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Progress")
	TArray<int32> PlacedParts;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Progress")
	bool bCompleted = false;
};
