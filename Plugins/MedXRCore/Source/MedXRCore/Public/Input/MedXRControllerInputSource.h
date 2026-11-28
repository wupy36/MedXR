#pragma once

#include "CoreMinimal.h"
#include "Input/MedXRInputSource.h"

class APlayerController;
class UInputAction;
class FMedXRXRKeyWatcher;

/** Enhanced Input actions the controller source reads. Any null entry falls back to raw OpenXR keys. */
struct FMedXRControllerBindings
{
	TWeakObjectPtr<const UInputAction> SelectLeft;
	TWeakObjectPtr<const UInputAction> SelectRight;
	TWeakObjectPtr<const UInputAction> GripLeft;
	TWeakObjectPtr<const UInputAction> GripRight;
	TWeakObjectPtr<const UInputAction> Menu;
};

/**
 * Tracked motion controllers through OpenXR (pose) and Enhanced Input (buttons).
 * Buttons are also read from a Slate input preprocessor: OpenXR delivers them as gamepad-style events, which go to
 * the focused widget (e.g. a CommonUI button in a widget component) and never reach the player controller.
 * Threading: game thread.
 */
class MEDXRCORE_API FMedXRControllerInputSource final : public IMedXRInputSource
{
public:
	FMedXRControllerInputSource(APlayerController* InPlayerController, const FMedXRControllerBindings& InBindings);
	virtual ~FMedXRControllerInputSource() override;

	virtual FName GetSourceName() const override { return TEXT("Controller"); }
	virtual bool Poll(EControllerHand Hand, FMedXRHandState& Out) const override;

	/** X/Y menu button: the IA_Menu action value, with the raw keys as a fallback for other runtimes. */
	float ReadMenu() const;

private:
	float ReadAxis(const TWeakObjectPtr<const UInputAction>& Action, TConstArrayView<FKey> FallbackKeys) const;
	float ReadSigned(const FKey& Key) const;

	TWeakObjectPtr<APlayerController> PlayerController;
	FMedXRControllerBindings Bindings;

	/** Sees XR keys before Slate routes them, so a focused widget cannot swallow the trigger. */
	TSharedPtr<FMedXRXRKeyWatcher> KeyWatcher;
	FDelegateHandle DeactivateHandle;
	FDelegateHandle HeadsetRemovedHandle;
};
