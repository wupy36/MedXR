#pragma once

#include "CoreMinimal.h"
#include "Input/MedXRInputSource.h"

/**
 * Optical hand tracking through the engine's generic XR hand-tracking API (OpenXR XR_EXT_hand_tracking).
 * Select = thumb/index pinch, Grip = middle-finger curl. Pose is the pinch midpoint with palm orientation.
 * Aim: a ray from an estimated shoulder through the index knuckle (as Meta's system hand ray does), so a pinch can
 * press buttons and panels out of reach. The knuckle barely moves when pinching, so the ray holds still on a press.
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

	/** Shoulder estimate relative to the head: down and out to the hand's side (cm). */
	float ShoulderDropCm = 15.f;
	float ShoulderWidthCm = 17.f;

	/** Per-frame blend towards the new aim direction (0..1); lower is steadier. */
	float AimSmoothing = 0.35f;

private:
	TWeakObjectPtr<UObject> WorldContext;
	/** Smoothed aim direction per hand (0 = left, 1 = right); zero until first tracked. */
	mutable FVector AimDir[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
