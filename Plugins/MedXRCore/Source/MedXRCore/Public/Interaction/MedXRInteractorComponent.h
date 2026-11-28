#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Input/MedXRHandState.h"
#include "MedXRInteractorComponent.generated.h"

class IMedXRInputSource;
class IMedXRInteractable;
class APlayerController;
class UStaticMeshComponent;
class UWidgetInteractionComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMedXRInputSourceChanged, UMedXRInteractorComponent*, Interactor, FName, NewSource);

/**
 * One per hand. The only ticking piece of the interaction layer.
 * Owns: choosing an input source each frame, following the hand pose, hover query (sphere overlap),
 *       select/release with hysteresis, poke routing and haptics for its hand.
 * Must not: know concrete interactable classes. It talks to IMedXRInteractable only.
 * Threading: game thread. Input sources are owned by the pawn and outlive this component.
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRCORE_API UMedXRInteractorComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UMedXRInteractorComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR")
	EControllerHand Hand = EControllerHand::Right;

	UPROPERTY(BlueprintAssignable, Category = "MedXR")
	FOnMedXRInputSourceChanged OnInputSourceChanged;

	/** Fires once per press of the grab input (trigger), whatever it hit. Used to retire the controller hint. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnGrabPressed, UMedXRInteractorComponent*);
	FOnGrabPressed OnGrabPressed;

	/** Sources are tried in order: hand tracking first if preferred and tracked, else controller. */
	void SetInputSources(const IMedXRInputSource* InControllerSource, const IMedXRInputSource* InHandSource);

	const FMedXRHandState& GetHandState() const { return State; }
	const FTransform& GetHandPose() const { return State.Pose; }
	FName GetActiveSourceName() const { return ActiveSourceName; }

	/** Grab value that drives select: the trigger on a controller (bTriggerOnlyGrab), else max(Select, Grip). */
	float GetGrabValue() const;

	/** Select (trigger or pinch) is past the press threshold. Menus respond to select only, never to grip. */
	bool IsSelectHeld() const;

	/** One-line live input readout for the on-controller debug text. */
	FString GetDebugString() const;

	/** True while this hand is driven by a motion controller (not hand tracking). */
	bool IsUsingController() const { return ActiveSourceName == TEXT("Controller"); }

	/** Precision mode = grip and trigger both held while grabbing. */
	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool IsPrecisionRequested() const;

	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool IsHolding() const { return HeldObject.IsValid(); }

	/** Drop whatever is held (e.g. when another hand takes it, or a level unloads). */
	void ForceRelease();

	// ---- World-space UI ----
	/**
	 * Lets this hand point at world-space panels. The pointer traces along its own forward axis; the interactor
	 * moves it with the hand, presses it with select when no 3D interactable is in reach, and plays the UI haptics.
	 * RayVisual (optional) is a unit cylinder along +X that is shown and stretched while the ray is on a panel.
	 */
	void SetWidgetPointer(UWidgetInteractionComponent* InPointer, UStaticMeshComponent* InRayVisual);

	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool IsPointingAtWidget() const;

	// ---- Haptics ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Haptics")
	void PlayHaptic(float Amplitude, float DurationSeconds, float Frequency = 1.f);

	void PlayHapticTick();
	void PlayHapticGrab();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void PollInput();
	void UpdateHover();
	void UpdateSelect(float DeltaTime);
	/** bPausedOnly: only buttons flagged bWorksWhilePaused can be poked (the game is paused). */
	void UpdatePoke(bool bPausedOnly = false);
	void UpdateWidgetPointer();
	void UpdateGrabEdges(bool& bOutPressed, bool& bOutReleased);
	void ReleaseWidgetPress();
	float GetHapticScale() const;

	/**
	 * Highest-priority, then closest, interactable in the sphere. Candidates are filtered before choosing:
	 * pokes skip buttons riding on this same hand, and with bPausedOnly anything not flagged bWorksWhilePaused.
	 */
	IMedXRInteractable* FindBestInteractable(const FVector& Center, float Radius, bool bPokeables, bool bPausedOnly = false) const;
	/** First selectable interactable along the aim ray (controllers only), with its distance. */
	IMedXRInteractable* FindRayInteractable(float& OutDistance) const;
	static IMedXRInteractable* ResolveInteractable(UPrimitiveComponent* Hit, bool bPokeables);
	static IMedXRInteractable* AsInteractable(const TWeakObjectPtr<UObject>& Obj);

	APlayerController* GetPlayerController() const;
	void StopHaptics();

	const IMedXRInputSource* ControllerSource = nullptr;
	const IMedXRInputSource* HandSource = nullptr;
	FName ActiveSourceName = NAME_None;

	FMedXRHandState State;
	bool bGrabDown = false;

	TWeakObjectPtr<UObject> HoveredObject;
	TWeakObjectPtr<UObject> HeldObject;
	TWeakObjectPtr<UObject> PokedObject;
	/** HoveredObject came from the aim ray rather than the reach sphere. */
	bool bHoverByRay = false;
	float RayHoverDistance = 0.f;
	/** Push button under the aim ray (controllers): the trigger presses it. */
	mutable TWeakObjectPtr<class UMedXRPokeButtonComponent> RayButton;
	/** Diagnostic: what the last aim-ray trace hit. */
	mutable FString LastRayHitName;

	FTimerHandle HapticStopTimer;

	TWeakObjectPtr<UWidgetInteractionComponent> WidgetPointer;
	TWeakObjectPtr<UStaticMeshComponent> RayVisual;
	/** Pointer offset from the grip, used when the source has no aim pose (hand tracking). */
	FTransform PointerGripRelative = FTransform::Identity;
	bool bWidgetPressed = false;
	bool bWasOverInteractableWidget = false;
};
