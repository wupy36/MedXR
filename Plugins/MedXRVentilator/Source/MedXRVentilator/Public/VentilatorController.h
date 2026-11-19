#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Sim/LungModel.h"
#include "Sim/VentAlarms.h"
#include "VentScenarioDefinition.h"
#include "VentilatorController.generated.h"

class UMedXRSessionLogger;

UENUM(BlueprintType)
enum class EVentState : uint8
{
	Off,
	Standby,
	Ventilating,
	Alarm,
};

/**
 * How urgently an alarm needs attention, for UI colour and ordering (high / medium / low).
 * Ventilator-local on purpose: the UI depends on the stations, never the other way round.
 */
UENUM(BlueprintType)
enum class EVentAlarmPriority : uint8
{
	None,
	/** Advisory, e.g. "in standby, not ventilating". */
	Low,
	Medium,
	High,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVentStateChanged, EVentState, From, EVentState, To);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVentAlarmsChanged, int32, AlarmMask);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVentScenarioFinished, int32, Responded, int32, Expected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVentPendingChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVentSilenceChanged, bool, bSilenced);

/**
 * The ventilator brain.
 * Owns: the lung model, settings, state machine, alarm evaluation, scenario runner and the sample ring buffer.
 * Steps the model at a fixed SimHz on an accumulator, decoupled from the 72/90 Hz render rate.
 * Must not: draw anything. The screen reads the buffer through ForEachSample and never writes.
 * Threading: game thread. The screen paints on the game thread too (widget component), so no locking.
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRVENTILATOR_API UVentilatorController : public UActorComponent
{
	GENERATED_BODY()

public:
	UVentilatorController();

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Vent")
	FOnVentStateChanged OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Vent")
	FOnVentAlarmsChanged OnAlarmsChanged;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Vent")
	FOnVentScenarioFinished OnScenarioFinished;

	/** Fires on every Propose*, ConfirmPending and CancelPending. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Vent")
	FOnVentPendingChanged OnPendingChanged;

	/** Fires when the audible alarm is silenced, the silence expires, or a newly raised alarm breaks it. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Vent")
	FOnVentSilenceChanged OnSilenceChanged;

	/**
	 * When true, dial input (the Adjust* entry points) proposes a change the learner must confirm, like a real
	 * ventilator. When false, dial input applies immediately. The Set* functions always apply immediately.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Vent")
	bool bRequireConfirm = true;

	// ---- State machine ----
	bool TryTransition(EVentState To, FName Reason);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void TogglePower();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ToggleVentilation();
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") EVentState GetState() const { return State; }

	// ---- Settings (learner inputs) ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetPressureControl(bool bPressureControl);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetTidalVolume(float mL);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetInspPressure(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetPEEP(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetRespRate(float bpm);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetCircuitConnected(bool bConnected);

	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsPressureControl() const { return Model.Set.Mode == EVentMode::PressureControl; }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsCircuitConnected() const { return Model.bCircuitConnected; }

	// ---- Pending settings (propose, then confirm or cancel) ----
	// Propose* clamps exactly like the matching Set*. Nothing reaches the model until ConfirmPending.
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ProposeMode(bool bPressureControl);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ProposeTidalVolume(float mL);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ProposeInspPressure(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ProposePEEP(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ProposeRespRate(float bpm);

	/** Applies every pending field through the Set* paths (so logging and learner actions match), then clears them. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ConfirmPending();

	/** Drops every pending field without touching the model. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void CancelPending();

	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool HasPending() const { return PendingMask != 0; }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsModePending() const { return HasPendingField(EPendingField::Mode); }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsTidalVolumePending() const { return HasPendingField(EPendingField::TidalVolume); }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsInspPressurePending() const { return HasPendingField(EPendingField::InspPressure); }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsPEEPPending() const { return HasPendingField(EPendingField::PEEP); }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsRespRatePending() const { return HasPendingField(EPendingField::RespRate); }

	// The pending value when that field is pending, otherwise the applied value, so a UI can always show "what it will be".
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool GetPendingPressureControl() const;
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") float GetPendingTidalVolume() const;
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") float GetPendingInspPressure() const;
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") float GetPendingPEEP() const;
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") float GetPendingRespRate() const;

	// ---- Dial and button entry points: propose when bRequireConfirm, otherwise apply immediately ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustMode(bool bPressureControl);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustTidalVolume(float mL);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustInspPressure(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustPEEP(float cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustRespRate(float bpm);

	/** The primary dial: Pinsp in PC, Vt in VC, following the pending mode when a mode change is pending. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void AdjustPrimary(float Value);

	// ---- Alarm silence ----
	/**
	 * Mutes the audible alarm for Seconds. Active alarms stay active. An alarm that was not active when Silence was
	 * pressed breaks the silence; one that was active and merely flickers off and on breath by breath does not.
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SilenceAlarms(float Seconds = 120.f);
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsSilenced() const { return SilenceRemaining > 0.f; }
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") float GetSilenceRemaining() const { return SilenceRemaining; }

	/** The audio gate: true while any alarm is active and not silenced. Whatever plays the alarm tone must check this. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsAlarmAudible() const { return ActiveAlarms != EVentAlarm::None && !IsSilenced(); }

	// ---- Alarm priority ----
	/** Disconnect and HighPressure are High; LowTidalVolume and LowPressure are Medium. A mask maps to its highest. */
	static EVentAlarmPriority GetAlarmPriority(EVentAlarm Alarms);

	/** Blueprint form of GetAlarmPriority, taking the int mask that OnAlarmsChanged broadcasts. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") static EVentAlarmPriority GetAlarmPriorityForMask(int32 AlarmMask);

	/** Highest priority among active alarms; Low (advisory) in Standby with no alarms; None otherwise. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") EVentAlarmPriority GetHighestAlarmPriority() const;

	// ---- Patient (scenario-driven) ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetCompliance(float mL_per_cmH2O);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetResistance(float cmH2O_per_L_s);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetLeakFraction(float Fraction);

	// ---- Scenario ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void StartScenario(UVentScenarioDefinition* Scenario);
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool IsScenarioRunning() const { return ActiveScenario != nullptr; }

	// ---- Read-only views for UI ----
	const FVentSettings& GetSettings() const { return Model.Set; }
	const FLungParams& GetLungParams() const { return Model.Lung; }
	EVentAlarm GetActiveAlarms() const { return ActiveAlarms; }
	float GetLastPeakPressure() const { return Tracker.LastPeakPaw; }
	float GetLastExhaledVt() const { return Tracker.LastExhaledVt_mL; }
	const FVentSample& GetLatestSample() const { return Latest; }
	float GetBufferSeconds() const;

	/** Oldest to newest. */
	void ForEachSample(TFunctionRef<void(const FVentSample&)> Visitor) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Everything TickComponent does after Super: silence countdown, sim stepping, alarms, scenario. Tests call it directly. */
	void AdvanceSimulation(float DeltaTime);

protected:
	virtual void BeginPlay() override;

private:
	enum class EPendingField : uint8
	{
		Mode         = 1 << 0,
		TidalVolume  = 1 << 1,
		InspPressure = 1 << 2,
		PEEP         = 1 << 3,
		RespRate     = 1 << 4,
	};
	bool HasPendingField(EPendingField F) const { return (PendingMask & static_cast<uint8>(F)) != 0; }
	void MarkPending(EPendingField F);
	void SetSilenceRemaining(float Seconds);
	void EnsureSampleBuffer();

	void EvaluateAlarms();
	void UpdateScenario();
	void RecordLearnerAction(EVentLearnerAction Action);
	void LogSetting(const TCHAR* Name, float Value);
	UMedXRSessionLogger* GetLogger() const;

	FLungModel Model;
	FVentAlarmTracker Tracker;
	FVentAlarmLimits Limits;

	/** Proposed settings; only the fields flagged in PendingMask mean anything. */
	FVentSettings PendingSet;
	uint8 PendingMask = 0;

	float SilenceRemaining = 0.f;

	/** Alarms acknowledged by the current silence. Cleared when the silence ends. */
	EVentAlarm SilencedMask = EVentAlarm::None;

	EVentState State = EVentState::Off;
	EVentAlarm ActiveAlarms = EVentAlarm::None;

	/** Compliance the clinician "set the alarms for": baseline for the PC low-Vt check. */
	float ReferenceCompliance = 50.f;

	float SimDt = 0.01f;
	float Accum = 0.f;
	float SimTime = 0.f;

	TArray<FVentSample> Samples; // fixed-size ring
	int32 Head = 0;
	int32 NumValid = 0;
	FVentSample Latest;

	// Scenario runtime
	UPROPERTY(Transient)
	TObjectPtr<UVentScenarioDefinition> ActiveScenario;

	struct FPendingResponse
	{
		int32 EventIndex = INDEX_NONE;
		TArray<EVentLearnerAction> Acceptable;
		float RaisedAt = 0.f;
		float Deadline = 0.f;
	};
	float ScenarioStartTime = 0.f;
	int32 NextScenarioEvent = 0;
	int32 ExpectedResponses = 0;
	int32 CorrectResponses = 0;
	TArray<FPendingResponse> Pending;
};
