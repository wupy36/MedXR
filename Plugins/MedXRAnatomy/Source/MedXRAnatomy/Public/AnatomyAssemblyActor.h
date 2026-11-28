#pragma once

#include "CoreMinimal.h"
#include "AnatomyAssemblyTypes.h"
#include "GameFramework/Actor.h"
#include "Training/MedXRTrainingTypes.h"
#include "AnatomyAssemblyActor.generated.h"

class AAnatomyPartActor;
class UAnatomyAssemblyDefinition;
class UBoxComponent;
class UMedXRGrabbableComponent;
class UMedXRInteractorComponent;
class UMedXRSnapTargetComponent;
class UStaticMeshComponent;
class AMedXRWorldPanel;
class UAnatomyGuideViewModel;
class UMedXRView;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnatomyAssemblyCompleted, const FAnatomyAssemblyResults&, Results);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAnatomyPartEvent, AAnatomyPartActor*, Part, int32, PartIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnAnatomyPartAttempt, AAnatomyPartActor*, Part, int32, PartIndex, float, PosErrMm, float, RotErrDeg);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnAnatomySnapStateChanged, AAnatomyPartActor*, Part, int32, PartIndex, EAnatomySnapState, NewState, EAnatomySnapState, OldState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAnatomyAssemblyStateChanged);

/**
 * Builds an anatomy station from a UAnatomyAssemblyDefinition: snap targets + ghosts under the assembly root,
 * loose parts scattered on a tray. Tracks completion, misses, placement error and per-part snap state.
 * The assembly root is a grab handle (two-hand rotate/scale); snapped parts follow it, and snap tolerances stay mm-true.
 * Training mode (from UMedXRTrainingSubsystem, Learn if absent) decides ghost visibility; progress is saved per placed part.
 * Part indices in this API are indices into Definition->Parts (the same as AAnatomyPartActor::GetPartIndex()).
 * Owns: spawned parts, ghosts, scoring, snap state. Must not: know input devices or UI types.
 * Threading: game thread. Ticks only while a part is held, a part shows Wrong, or a hint is showing.
 */
UCLASS()
class MEDXRANATOMY_API AAnatomyAssemblyActor : public AActor
{
	GENERATED_BODY()

public:
	AAnatomyAssemblyActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Anatomy")
	TObjectPtr<UAnatomyAssemblyDefinition> Definition;

	/** Placement forgiveness: each part snaps when within at least this distance of its target (per-part values can be looser). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy", meta = (Units = "mm", ClampMin = "0"))
	float MinSnapPosToleranceMm = 30.f;

	/** Placement forgiveness for rotation (per-part values can be looser). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy", meta = (Units = "deg", ClampMin = "0", ClampMax = "180"))
	float MinSnapRotToleranceDeg = 35.f;

	/** Where loose parts are scattered, relative to the assembly root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	FVector TrayOffset = FVector(0.0, 45.0, -5.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy", meta = (Units = "cm"))
	float ScatterRadiusCm = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	int32 RandomSeed = 7;

	/** The Guides toggle. Shows ghosts in Learn mode only; Practice uses ShowHint(), Assess shows none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	bool bShowGhosts = true;

	// ---- Events ----
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyAssemblyCompleted OnAssemblyCompleted;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyPartEvent OnPartGrabbed;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyPartEvent OnPartReleased;

	/** A part snapped to its target by hand (not fired for parts restored from saved progress). */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyPartAttempt OnPartPlaced;

	/** A wrong placement attempt: released within the near radius but outside tolerance. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyPartAttempt OnPartMissed;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomySnapStateChanged OnSnapStateChanged;

	/** Rebuild, mode, hint or ghost visibility changed: re-read the queries. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyAssemblyStateChanged OnAssemblyStateChanged;

	// ---- Guide panel ----
	/** Spawn the guide panel (StepCard + SnapStatus) beside the assembly at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Anatomy|Guide")
	bool bShowGuidePanel = true;

	/** Where the guide panel sits, relative to the assembly root (cm, not scaled with the model). It turns to face the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy|Guide")
	FVector GuidePanelOffset = FVector(0.0, -45.0, 30.0);

	/** Widget on the guide panel. Swap in a Widget Blueprint subclass to restyle it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Anatomy|Guide")
	TSubclassOf<UMedXRView> GuideWidgetClass;

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy|Guide")
	UAnatomyGuideViewModel* GetGuideViewModel() const { return GuideViewModel; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy|Guide")
	AMedXRWorldPanel* GetGuidePanel() const { return GuidePanel; }

	// ---- Commands ----
	/** Sets the Guides toggle (wrist button). Ghosts appear only if the mode allows (Learn). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void SetGhostsVisible(bool bVisible);

	/** Practice mode: show the ghost targets for HintSeconds (settings, default 4 s). No-op in Learn and Assess. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void ShowHint();

	/** Overrides the mode read from the training subsystem at BeginPlay (debug, tests). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void SetTrainingMode(EMedXRTrainingMode InMode);

	/** Explicit restart: clears the current module's saved progress, then destroys and respawns all parts. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void Rebuild();

	// ---- Queries ----
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	EMedXRTrainingMode GetTrainingMode() const { return Mode; }

	/** Parts spawned (definition entries without a mesh are skipped). */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	int32 GetPartCount() const { return PartActors.Num(); }

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	int32 GetPlacedCount() const { return PlacedCount; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	int32 GetMissCount() const { return Misses; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	bool IsComplete() const { return bCompleted; }

	/** The spawned part for a definition index, or null. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	AAnatomyPartActor* GetPart(int32 PartIndex) const;

	/** Label of a definition index (empty if out of range). */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	FText GetPartLabel(int32 PartIndex) const;

	/** Distance from a part to its target, in cm, measured assembly-local like the snap tolerances. -1 if unknown. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	float GetPartDistanceToTarget(const AAnatomyPartActor* Part) const;

	/** Rotation from a part to its target, in degrees. -1 if unknown. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	float GetPartAngleToTarget(const AAnatomyPartActor* Part) const;

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	EAnatomySnapState GetPartSnapState(const AAnatomyPartActor* Part) const;

	/**
	 * Seconds since the first part was grabbed this session (0 before that), frozen at completion.
	 * World time, so it stops while the game is paused. Time from a previous session is not carried over on Resume.
	 */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	float GetElapsedSeconds() const;

	/** Results so far; final once IsComplete(). */
	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	FAnatomyAssemblyResults GetResults() const;

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	bool AreGhostsShown() const;

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	bool IsHintActive() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Clear();
	void BuildParts();
	void HandleModeChanged(EMedXRTrainingMode NewMode);
	void SpawnGuide();
	void DestroyGuide();
	void RestoreProgress();
	void ApplyGhostVisibility();
	void UpdateTickEnabled();
	double Now() const;
	int32 FindSlot(const AAnatomyPartActor* Part) const;
	float SlotDistanceCm(int32 Slot) const;
	void SetSlotState(int32 Slot, TFunctionRef<void(AnatomySnap::FTracker&)> Change);

	UFUNCTION()
	void HandlePartSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg);

	UFUNCTION()
	void HandlePartGrabbed(UMedXRGrabbableComponent* Grabbable, UMedXRInteractorComponent* Interactor);

	UFUNCTION()
	void HandlePartReleased(UMedXRGrabbableComponent* Grabbable, UMedXRInteractorComponent* Interactor);

	UFUNCTION()
	void HandleWristToggle(bool bOn);

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UBoxComponent> AssemblyRoot;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> BasePlate;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> Tray;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRGrabbableComponent> Handle;

	UPROPERTY(Transient)
	TObjectPtr<UAnatomyGuideViewModel> GuideViewModel;

	UPROPERTY(Transient)
	TObjectPtr<AMedXRWorldPanel> GuidePanel;

	// Slot arrays below run in parallel (one entry per spawned part).
	UPROPERTY(Transient)
	TArray<TObjectPtr<AAnatomyPartActor>> PartActors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMedXRSnapTargetComponent>> Targets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Ghosts;

	TArray<AnatomySnap::FTracker> Trackers;

	/** Indexed by definition index. */
	TArray<bool> Placed;

	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;
	AnatomySnap::FHintTimer Hint;
	bool bHintWasActive = false;
	FDelegateHandle ModeChangedHandle;

	/** True while RestoreProgress() snaps saved parts: no scoring, events or progress writes. */
	bool bRestoring = false;
	bool bCompleted = false;

	int32 PlacedCount = 0;
	int32 RestoredCount = 0;
	int32 Misses = 0;
	float SumPosErr = 0.f;
	float SumRotErr = 0.f;
	double FirstGrabTime = -1.0;
	double CompletedTime = -1.0;
};
