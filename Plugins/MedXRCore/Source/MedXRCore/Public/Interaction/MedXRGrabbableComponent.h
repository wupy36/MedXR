#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/MedXRInteractable.h"
#include "Math/MedXROneEuroFilter.h"
#include "MedXRGrabbableComponent.generated.h"

class UMedXRInteractorComponent;
class UMedXRSnapTargetComponent;
class UMedXRGrabbableComponent;
class UPrimitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMedXRGrabEvent, UMedXRGrabbableComponent*, Grabbable, UMedXRInteractorComponent*, Interactor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnMedXRSnapEvaluated, UMedXRGrabbableComponent*, Grabbable, bool, bSnapped, float, PosErrMm, float, RotErrDeg);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMedXRUnsnapped, UMedXRGrabbableComponent*, Grabbable);

/**
 * Makes a primitive grabbable: one-hand follow, precision mode (motion scaling + One Euro filter),
 * optional two-hand rotate/scale, and snap-on-release to an optional target.
 * Owns: the held object's transform while held.
 * Must not: tick (the interactor calls OnHeldUpdate), or know what station it lives in.
 * Threading: game thread.
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRCORE_API UMedXRGrabbableComponent : public UActorComponent, public IMedXRInteractable
{
	GENERATED_BODY()

public:
	UMedXRGrabbableComponent();

	/** Primitive that is moved and hit by the hover query. Defaults to the owner's root if that is a primitive. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Grab")
	void SetUpdatedPrimitive(UPrimitiveComponent* InPrimitive);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Grab")
	bool bAllowPrecision = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Grab")
	bool bAllowTwoHand = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Grab", meta = (EditCondition = "bAllowTwoHand"))
	float MinScale = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Grab", meta = (EditCondition = "bAllowTwoHand"))
	float MaxScale = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Grab")
	int32 Priority = 0;

	/** If set, releasing evaluates against this target and snaps when within tolerance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Snap")
	TObjectPtr<UMedXRSnapTargetComponent> SnapTarget;

	/** Snapped parts cannot be picked up again (anatomy). False lets you pull them off (e.g. a breathing-circuit connector). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Snap")
	bool bLockWhenSnapped = true;

	/**
	 * Grab, release and snap sounds. Off for objects whose station plays its own (e.g. the breathing-circuit connector).
	 * Native only (not saved), set from C++.
	 */
	bool bPlayGrabSounds = true;

	/** A failed snap within this many position tolerances of the target plays the "miss" cue; farther away is a plain release. */
	float NearMissToleranceMultiple = 4.f;

	/** Ray grab brings this object to the hand. Off for large handles (e.g. a whole assembly), which are moved from where they are. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR")
	bool bPullOnRayGrab = true;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Grab")
	FOnMedXRGrabEvent OnGrabbed;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Grab")
	FOnMedXRGrabEvent OnReleased;

	/** Fired on every release that has a snap target, pass or fail, with both errors (placement-accuracy metric). */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Snap")
	FOnMedXRSnapEvaluated OnSnapEvaluated;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Snap")
	FOnMedXRUnsnapped OnUnsnapped;

	UFUNCTION(BlueprintPure, Category = "MedXR|Grab")
	bool IsHeld() const { return Holders.Num() > 0; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Snap")
	bool IsSnapped() const { return bSnapped; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Grab")
	bool IsPrecisionActive() const { return bPrecisionActive; }

	/** Programmatic snap (used for scenario resets and tests). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Snap")
	void SnapNow();

	// IMedXRInteractable
	virtual UPrimitiveComponent* GetInteractionPrimitive() const override;
	virtual int32 GetInteractionPriority() const override { return Priority; }
	virtual bool CanSelect(const UMedXRInteractorComponent* Interactor) const override;
	virtual void OnSelect(UMedXRInteractorComponent* Interactor) override;
	virtual void OnHeldUpdate(UMedXRInteractorComponent* Interactor, float DeltaTime) override;
	virtual void OnRelease(UMedXRInteractorComponent* Interactor) override;

	/**
	 * Ray grab: moves the object so its bounds centre sits at the holding hand. Call right after OnSelect, one-handed only.
	 * Happens once per object: later ray grabs hold it where it is.
	 */
	void PullToHand(const UMedXRInteractorComponent* Interactor);

	/** Turns a one-handed hold about the world vertical through the object's centre (thumbstick left/right). */
	void AdjustHoldYaw(const UMedXRInteractorComponent* Interactor, float DeltaDeg);

	/** Moves a one-handed hold along a world direction (thumbstick push/pull), keeping it between MinCm and MaxCm from the hand. */
	void AdjustHoldDistance(const UMedXRInteractorComponent* Interactor, const FVector& WorldDelta, float MinCm, float MaxCm);

	/** Two-hand rotate + scale about the hands' midpoint. Public for tests. */
	void UpdateTwoHand(const FVector& L, const FVector& R);

protected:
	virtual void OnRegister() override;

private:
	void UpdateOneHand(UMedXRInteractorComponent* Interactor, float DeltaTime);
	void BeginTwoHand();
	void CacheGrabOffset(const UMedXRInteractorComponent* Interactor);
	void Unsnap();
	/** Snaps if within tolerance; returns the release cue (snap success, near miss, or plain release). */
	FName EvaluateSnapOnRelease();

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> UpdatedPrimitive;

	TArray<TWeakObjectPtr<UMedXRInteractorComponent>, TInlineAllocator<2>> Holders;
	FTransform GrabOffset = FTransform::Identity;
	bool bSnapped = false;
	bool bPulledToHand = false;

	// Precision mode
	bool bPrecisionActive = false;
	FTransform ObjAtEngage = FTransform::Identity;
	FVector HandAtEngage = FVector::ZeroVector;
	FQuat HandRotAtEngage = FQuat::Identity;
	FMedXROneEuroVec PosFilter;
	FMedXROneEuroQuat RotFilter;

	// Two-hand
	FVector InitL = FVector::ZeroVector;
	FVector InitR = FVector::ZeroVector;
	FTransform InitObj = FTransform::Identity;
};
