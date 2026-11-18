#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct FMedXRHandState;

/**
 * Vendor-agnostic hand input. Controller, hand-tracking and (later) custom HID devices implement this.
 * Owns: nothing; it is a read-only view onto a device.
 * Must not: move components, play haptics, or know about interactables.
 * Threading: Poll is called on the game thread once per hand per frame.
 *
 * Adding a new device (Pico, a custom fluoroscopy controller, an optical tracker) is one class that implements Poll.
 */
class MEDXRCORE_API IMedXRInputSource
{
public:
	virtual ~IMedXRInputSource() = default;

	/** Stable short name for logs and telemetry, e.g. "Controller", "Hands". */
	virtual FName GetSourceName() const = 0;

	/** Fill Out for Hand. Returns false (and sets Out.bTracked = false) if this source has no data for that hand this frame. */
	virtual bool Poll(EControllerHand Hand, FMedXRHandState& Out) const = 0;
};
