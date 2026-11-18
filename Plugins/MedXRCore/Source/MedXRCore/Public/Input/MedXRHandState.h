#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "MedXRHandState.generated.h"

/**
 * One hand's input for one frame, independent of the device that produced it.
 * Everything downstream of IMedXRInputSource sees only this struct.
 */
USTRUCT(BlueprintType)
struct MEDXRCORE_API FMedXRHandState
{
	GENERATED_BODY()

	/** Grip pose, world space. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR")
	FTransform Pose = FTransform::Identity;

	/** Fingertip / aim tip used for poke UI, world space. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR")
	FVector PokeTip = FVector::ZeroVector;

	/** Trigger or pinch, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR")
	float Select = 0.f;

	/** Grip button or fist curl, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR")
	float Grip = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR")
	bool bTracked = false;
};
