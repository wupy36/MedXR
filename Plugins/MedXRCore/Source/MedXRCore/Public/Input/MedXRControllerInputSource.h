#pragma once

#include "CoreMinimal.h"
#include "Input/MedXRInputSource.h"

class APlayerController;
class UInputAction;

/** Enhanced Input actions the controller source reads. Any null entry falls back to raw OpenXR keys. */
struct FMedXRControllerBindings
{
	TWeakObjectPtr<const UInputAction> SelectLeft;
	TWeakObjectPtr<const UInputAction> SelectRight;
	TWeakObjectPtr<const UInputAction> GripLeft;
	TWeakObjectPtr<const UInputAction> GripRight;
};

/**
 * Tracked motion controllers through OpenXR (pose) and Enhanced Input (buttons).
 * Threading: game thread.
 */
class MEDXRCORE_API FMedXRControllerInputSource final : public IMedXRInputSource
{
public:
	FMedXRControllerInputSource(APlayerController* InPlayerController, const FMedXRControllerBindings& InBindings);

	virtual FName GetSourceName() const override { return TEXT("Controller"); }
	virtual bool Poll(EControllerHand Hand, FMedXRHandState& Out) const override;

private:
	float ReadAxis(const TWeakObjectPtr<const UInputAction>& Action, TConstArrayView<FKey> FallbackKeys) const;

	TWeakObjectPtr<APlayerController> PlayerController;
	FMedXRControllerBindings Bindings;
};
