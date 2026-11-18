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

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVentStateChanged, EVentState, From, EVentState, To);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVentAlarmsChanged, int32, AlarmMask);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVentScenarioFinished, int32, Responded, int32, Expected);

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

protected:
	virtual void BeginPlay() override;

private:
	void EvaluateAlarms();
	void UpdateScenario();
	void RecordLearnerAction(EVentLearnerAction Action);
	void LogSetting(const TCHAR* Name, float Value);
	UMedXRSessionLogger* GetLogger() const;

	FLungModel Model;
	FVentAlarmTracker Tracker;
	FVentAlarmLimits Limits;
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
