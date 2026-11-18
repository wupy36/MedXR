#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Input/MedXRHandState.h"
#include "MedXRInteractorComponent.generated.h"

class IMedXRInputSource;
class IMedXRInteractable;
class APlayerController;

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

	/** Sources are tried in order: hand tracking first if preferred and tracked, else controller. */
	void SetInputSources(const IMedXRInputSource* InControllerSource, const IMedXRInputSource* InHandSource);

	const FMedXRHandState& GetHandState() const { return State; }
	const FTransform& GetHandPose() const { return State.Pose; }
	FName GetActiveSourceName() const { return ActiveSourceName; }

	/** Grab value that drives select: max(Select, Grip). */
	float GetGrabValue() const { return FMath::Max(State.Select, State.Grip); }

	/** Precision mode = grip and trigger both held while grabbing. */
	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool IsPrecisionRequested() const;

	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool IsHolding() const { return HeldObject.IsValid(); }

	/** Drop whatever is held (e.g. when another hand takes it, or a level unloads). */
	void ForceRelease();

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
	void UpdatePoke();

	IMedXRInteractable* FindBestInteractable(const FVector& Center, float Radius, bool bPokeables) const;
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

	FTimerHandle HapticStopTimer;
};
