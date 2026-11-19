#pragma once

#include "CoreMinimal.h"
#include "AnatomyAssemblyTypes.h"
#include "Engine/TimerHandle.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "AnatomyGuideViewModel.generated.h"

class AAnatomyAssemblyActor;
class AAnatomyPartActor;

/** Everything the anatomy guide shows, gathered from the assembly. Plain data so the mapping is testable without a world. */
struct FAnatomyGuideInput
{
	FText ModuleName;
	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;
	int32 PartCount = 0;
	int32 PlacedCount = 0;
	/** The part the title asks for: the focus part if it is not placed yet, else the first unplaced part. */
	FText NextLabel;
	bool bHintActive = false;
	bool bComplete = false;
	FAnatomyAssemblyResults Results;

	/** The part last picked up (drives the SnapStatus). */
	bool bHasFocus = false;
	EAnatomySnapState FocusState = EAnatomySnapState::Ghost;
	FText FocusLabel;
	float FocusDistanceCm = -1.f;
};

/**
 * Guide panel for the anatomy station: a StepCard ("Place the <part>", step PlacedCount+1 of PartCount) over a
 * SnapStatus for the part in hand.
 *  - Learn: the full card (title and body).
 *  - Practice: the body is hidden; the secondary "Hint" button calls AAnatomyAssemblyActor::ShowHint(), and the body
 *    shows while the hint lasts.
 *  - Assess: title only, no hint button, no distance hint, and Near reads as Held (proximity is a hint).
 *  - Complete (all modes): a results step (time, misses, mode). Primary "Return to hub", secondary "Restart".
 *
 * Driven by the assembly actor's delegates; InitializeViewModel(Assembly) binds. Owned by the assembly actor.
 * Owns: guide text and the commands. Must not: reference widgets.
 * Threading: game thread only.
 */
UCLASS(BlueprintType)
class MEDXRANATOMY_API UAnatomyGuideViewModel : public UMedXRGuideViewModel
{
	GENERATED_BODY()

public:
	/** Context must be the AAnatomyAssemblyActor to follow. */
	virtual void InitializeViewModel(UObject* Context) override;
	virtual void DeinitializeViewModel() override;

	/** Re-reads the assembly. Called on every assembly event, and at 4 Hz while a part is held (distance hint). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void RefreshFromAssembly();

	/** Writes the step and snap viewmodels from Input. Public for tests. */
	void Apply(const FAnatomyGuideInput& Input);

	static EMedXRSnapState MapSnapState(EAnatomySnapState State);

	/** "3 cm from target" while held, a retry line when wrong, empty otherwise. */
	static FText FormatSnapHint(EAnatomySnapState State, float DistanceCm);

	/** m:ss */
	static FText FormatElapsed(float Seconds);

	bool IsShowingResults() const { return bShowingResults; }

private:
	void Unbind();
	void UpdatePolling(bool bNeeded);
	void HandlePrimary();
	void HandleSecondary();

	UFUNCTION()
	void HandleSnapStateChanged(AAnatomyPartActor* Part, int32 PartIndex, EAnatomySnapState NewState, EAnatomySnapState OldState);

	UFUNCTION()
	void HandlePartGrabbed(AAnatomyPartActor* Part, int32 PartIndex);

	UFUNCTION()
	void HandleCompleted(const FAnatomyAssemblyResults& Results);

	UFUNCTION()
	void HandleAssemblyStateChanged();

	TWeakObjectPtr<AAnatomyAssemblyActor> Assembly;
	TWeakObjectPtr<AAnatomyPartActor> FocusPart;
	FTimerHandle PollTimer;
	FDelegateHandle PrimaryHandle;
	FDelegateHandle SecondaryHandle;
	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;
	bool bShowingResults = false;
};
