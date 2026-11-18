#pragma once

#include "CoreMinimal.h"
#include "Input/MedXRInputSource.h"

/**
 * Optical hand tracking through the engine's generic XR hand-tracking API (OpenXR XR_EXT_hand_tracking).
 * Select = thumb/index pinch, Grip = middle-finger curl. Pose is the pinch midpoint with palm orientation.
 * Threading: game thread.
 */
class MEDXRCORE_API FMedXRHandTrackingInputSource final : public IMedXRInputSource
{
public:
	explicit FMedXRHandTrackingInputSource(UObject* InWorldContext);

	virtual FName GetSourceName() const override { return TEXT("Hands"); }
	virtual bool Poll(EControllerHand Hand, FMedXRHandState& Out) const override;

	/** Pinch mapping: fully closed at PinchClosedCm, fully open at PinchOpenCm (thumb-tip to index-tip distance). */
	float PinchClosedCm = 1.5f;
	float PinchOpenCm = 4.5f;

private:
	TWeakObjectPtr<UObject> WorldContext;
};
