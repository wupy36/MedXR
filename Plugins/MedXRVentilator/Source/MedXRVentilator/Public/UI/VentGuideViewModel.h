#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Training/MedXRTrainingTypes.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "VentilatorController.h"
#include "VentGuideViewModel.generated.h"

/**
 * The ventilator guide: six steps shown on a StepCard beside the device.
 *  1 Power on.  2 Choose the mode.  3 VT 420 mL (VC) or Pinsp 18 cmH2O (PC).  4 RR 16 and PEEP 8.  5 Start.
 *  6 Run the scenario and respond to the alarm.
 * A step completes when the controller shows its result (applied, i.e. confirmed, settings), so steps done early
 * are skipped. Each completed step is saved through UMedXRTrainingSubsystem::RecordStepsDone; the last one RecordCompleted.
 *
 * Modes: Learn shows the whole card. Practice hides the body behind a Hint button. Assess hides the guide until the
 * end and then shows the results.
 *
 * Model: one UVentilatorController (SetController). Polls it at 4 Hz and reacts to its state and scenario events.
 * Owns: the step state and a core-ticker registration. The Step sub-viewmodel is the StepCard's viewmodel.
 * Must not: change ventilator settings (the learner does that); start a scenario itself (it asks via OnRunScenario).
 * Threading: game thread only.
 */
UCLASS(BlueprintType)
class MEDXRVENTILATOR_API UVentGuideViewModel : public UMedXRGuideViewModel
{
	GENERATED_BODY()

public:
	UVentGuideViewModel();

	static constexpr int32 StepCount = 6;
	static constexpr float TargetTidalVolume = 420.f;
	static constexpr float TargetInspPressure = 18.f;
	static constexpr float TargetRespRate = 16.f;
	static constexpr float TargetPEEP = 8.f;

	/** Reads the training mode from UMedXRTrainingSubsystem (Learn when there is none). */
	virtual void InitializeViewModel(UObject* Context) override;
	virtual void DeinitializeViewModel() override;
	virtual void BeginDestroy() override;

	/** Binds to a controller and restarts the guide at step 1. Null clears. */
	void SetController(UVentilatorController* InController);

	/** Overrides the training mode (tests, or a station without the subsystem). Re-applies the current card. */
	void SetTrainingMode(EMedXRTrainingMode InMode);
	EMedXRTrainingMode GetTrainingMode() const { return TrainingMode; }

	/** Whether "Run scenario" can do anything (the station has a scenario asset). */
	void SetHasScenario(bool bInHasScenario);

	/** Step 6's primary button: the station starts its scenario. */
	FSimpleMulticastDelegate OnRunScenario;

	/** 0-based index of the current step; StepCount once finished. */
	int32 GetCurrentStep() const { return Current; }
	bool IsFinished() const { return Current >= StepCount; }
	int32 GetScenarioResponded() const { return Responded; }
	int32 GetScenarioExpected() const { return Expected; }

	/** Re-checks the current step against the controller. Tests call it directly. */
	void Poll();

private:
	UFUNCTION() void HandleStateChanged(EVentState From, EVentState To);
	UFUNCTION() void HandlePendingChanged();
	UFUNCTION() void HandleScenarioFinished(int32 InResponded, int32 InExpected);

	void HandlePrimary();
	void HandleSecondary();

	bool IsStepDone(int32 Index) const;
	void Advance();
	void ApplyCard();
	void Unbind();
	void StopTicker();

	UPROPERTY(Transient)
	TWeakObjectPtr<UVentilatorController> Controller;

	EMedXRTrainingMode TrainingMode = EMedXRTrainingMode::Learn;
	int32 Current = 0;
	int32 InitialMode = 0; // EVentMode when the controller was bound
	bool bModeChosen = false;
	bool bHintShown = false;
	bool bHasScenario = false;
	bool bScenarioStarted = false;
	bool bScenarioDone = false;
	int32 Responded = 0;
	int32 Expected = 0;
	double StartTime = 0.0;
	double FinishTime = 0.0;
	FTSTicker::FDelegateHandle TickerHandle;
};
