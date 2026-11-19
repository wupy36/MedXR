#include "VentilatorController.h"

#include "MedXRVentSettings.h"
#include "MedXRVentilator.h"
#include "Telemetry/MedXRSessionLogger.h"

namespace VentClamp
{
	// Shared by Set* and Propose* so a proposed value is exactly what confirming will apply.
	float TidalVolume(float mL)     { return FMath::Max(0.f, mL); }
	float Pressure(float cmH2O)     { return FMath::Max(0.f, cmH2O); }
	float RespRate(float bpm)       { return FMath::Clamp(bpm, 1.f, 80.f); }
}

UVentilatorController::UVentilatorController()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVentilatorController::BeginPlay()
{
	Super::BeginPlay();

	const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
	SimDt = 1.f / FMath::Max(S->SimHz, 1.f);
	Samples.SetNumZeroed(FMath::Max(1, FMath::CeilToInt(S->BufferSeconds * S->SimHz)));
	Head = 0;
	NumValid = 0;

	Limits.LowPeakPressure_cmH2O   = S->LowPeakPressure_cmH2O;
	Limits.HighPeakPressure_cmH2O  = S->HighPeakPressure_cmH2O;
	Limits.LowExhaledVtFraction    = S->LowExhaledVtFraction;
	Limits.LowExhaledVtAbsolute_mL = S->LowExhaledVtAbsolute_mL;
	Limits.DisconnectPressure_cmH2O = S->DisconnectPressure_cmH2O;

	ReferenceCompliance = Model.Lung.Compliance_mL_per_cmH2O;
}

float UVentilatorController::GetBufferSeconds() const
{
	return Samples.Num() * SimDt;
}

UMedXRSessionLogger* UVentilatorController::GetLogger() const
{
	return UMedXRSessionLogger::Get(this);
}

void UVentilatorController::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceSimulation(DeltaTime);
}

void UVentilatorController::EnsureSampleBuffer()
{
	if (Samples.Num() == 0) // BeginPlay normally sizes it; tests drive the component without BeginPlay
	{
		const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
		Samples.SetNumZeroed(FMath::Max(1, FMath::CeilToInt(S->BufferSeconds / SimDt)));
		Head = 0;
		NumValid = 0;
	}
}

void UVentilatorController::AdvanceSimulation(float DeltaTime)
{
	if (IsSilenced())
	{
		SetSilenceRemaining(FMath::Max(0.f, SilenceRemaining - DeltaTime));
	}

	if (State != EVentState::Ventilating && State != EVentState::Alarm)
	{
		return;
	}

	EnsureSampleBuffer();
	Accum = FMath::Min(Accum + DeltaTime, 0.25f); // no spiral of death after a hitch
	while (Accum >= SimDt)
	{
		SimTime += SimDt;
		Latest = Model.Step(SimDt, SimTime);
		Samples[Head] = Latest;
		Head = (Head + 1) % Samples.Num();
		NumValid = FMath::Min(NumValid + 1, Samples.Num());
		Tracker.Accumulate(Latest);
		Accum -= SimDt;
	}

	if (Tracker.ConsumeBreathEnd())
	{
		EvaluateAlarms();
	}
	UpdateScenario();
}

void UVentilatorController::ForEachSample(TFunctionRef<void(const FVentSample&)> Visitor) const
{
	const int32 N = Samples.Num();
	if (N == 0)
	{
		return;
	}
	const int32 Start = (Head - NumValid + N) % N;
	for (int32 i = 0; i < NumValid; ++i)
	{
		Visitor(Samples[(Start + i) % N]);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// State machine

bool UVentilatorController::TryTransition(EVentState To, FName Reason)
{
	static const TMap<EVentState, TArray<EVentState>> Allowed = {
		{ EVentState::Off,         { EVentState::Standby } },
		{ EVentState::Standby,     { EVentState::Ventilating, EVentState::Off } },
		{ EVentState::Ventilating, { EVentState::Alarm, EVentState::Standby } },
		{ EVentState::Alarm,       { EVentState::Ventilating, EVentState::Standby } },
	};

	const TArray<EVentState>* Targets = Allowed.Find(State);
	if (!Targets || !Targets->Contains(To))
	{
		if (UMedXRSessionLogger* Logger = GetLogger())
		{
			Logger->LogError(TEXT("InvalidTransition"),
				FString::Printf(TEXT("%s -> %s"), *StaticEnum<EVentState>()->GetNameStringByValue((int64)State), *StaticEnum<EVentState>()->GetNameStringByValue((int64)To)),
				Reason);
		}
		return false;
	}

	const EVentState From = State;
	State = To;

	if (To == EVentState::Standby || To == EVentState::Off)
	{
		Accum = 0.f;
		if (ActiveAlarms != EVentAlarm::None)
		{
			ActiveAlarms = EVentAlarm::None;
			OnAlarmsChanged.Broadcast(0);
		}
		SetSilenceRemaining(0.f); // stopping resets the alarm system, mute included
	}
	if (From == EVentState::Standby && To == EVentState::Ventilating)
	{
		Tracker = FVentAlarmTracker();
	}

	UE_LOG(LogMedXRVent, Log, TEXT("Vent state %s -> %s (%s)"), *StaticEnum<EVentState>()->GetNameStringByValue((int64)From),
		*StaticEnum<EVentState>()->GetNameStringByValue((int64)To), *Reason.ToString());
	OnStateChanged.Broadcast(From, To);
	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("VentState"), StaticEnum<EVentState>()->GetNameStringByValue((int64)To), Reason);
	}
	return true;
}

void UVentilatorController::TogglePower()
{
	if (State == EVentState::Off)
	{
		TryTransition(EVentState::Standby, TEXT("PowerOn"));
	}
	else if (State == EVentState::Standby)
	{
		TryTransition(EVentState::Off, TEXT("PowerOff"));
	}
	else
	{
		// Real ventilators refuse power-off while ventilating; log it as a learner error.
		TryTransition(EVentState::Off, TEXT("PowerOffWhileVentilating"));
	}
}

void UVentilatorController::ToggleVentilation()
{
	if (State == EVentState::Standby)
	{
		TryTransition(EVentState::Ventilating, TEXT("Start"));
	}
	else
	{
		TryTransition(EVentState::Standby, TEXT("Stop"));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Alarms

void UVentilatorController::EvaluateAlarms()
{
	const float ExpectedVt = Model.Set.Mode == EVentMode::VolumeControl
		? Model.Set.TidalVolume_mL
		: ReferenceCompliance * Model.Set.InspPressure_cmH2O;

	const EVentAlarm NewAlarms = Tracker.Evaluate(Limits, Model.Set, ExpectedVt);
	if (NewAlarms == ActiveAlarms)
	{
		return;
	}

	const EVentAlarm Raised = NewAlarms & ~ActiveAlarms;
	const EVentAlarm Cleared = ActiveAlarms & ~NewAlarms;
	ActiveAlarms = NewAlarms;

	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		auto LogBits = [Logger, this](EVentAlarm Bits, const TCHAR* Type)
		{
			static const TPair<EVentAlarm, const TCHAR*> Names[] = {
				{ EVentAlarm::Disconnect, TEXT("Disconnect") }, { EVentAlarm::LowPressure, TEXT("LowPressure") },
				{ EVentAlarm::HighPressure, TEXT("HighPressure") }, { EVentAlarm::LowTidalVolume, TEXT("LowTidalVolume") },
			};
			for (const auto& N : Names)
			{
				if (EnumHasAnyFlags(Bits, N.Key))
				{
					Logger->LogEvent(Type, N.Value, NAME_None, Tracker.LastPeakPaw, Tracker.LastExhaledVt_mL);
				}
			}
		};
		LogBits(Raised, TEXT("AlarmRaised"));
		LogBits(Cleared, TEXT("AlarmCleared"));
	}

	// A condition that was not active when the learner pressed Silence must be heard. Alarms have no hysteresis
	// (FVentAlarmTracker re-evaluates each breath), so a silenced condition flickering off and back on does not count.
	if (IsSilenced() && (Raised & ~SilencedMask) != EVentAlarm::None)
	{
		SetSilenceRemaining(0.f);
		if (UMedXRSessionLogger* Logger = GetLogger())
		{
			Logger->LogEvent(TEXT("AlarmSilence"), TEXT("BrokenByNewAlarm"));
		}
	}

	OnAlarmsChanged.Broadcast(static_cast<int32>(ActiveAlarms));

	if (ActiveAlarms != EVentAlarm::None && State == EVentState::Ventilating)
	{
		TryTransition(EVentState::Alarm, TEXT("AlarmRaised"));
	}
	else if (ActiveAlarms == EVentAlarm::None && State == EVentState::Alarm)
	{
		TryTransition(EVentState::Ventilating, TEXT("AlarmCleared"));
	}
}

void UVentilatorController::SetSilenceRemaining(float Seconds)
{
	const bool bWas = IsSilenced();
	SilenceRemaining = Seconds;
	if (!IsSilenced())
	{
		SilencedMask = EVentAlarm::None;
	}
	if (bWas != IsSilenced())
	{
		OnSilenceChanged.Broadcast(IsSilenced());
	}
}

void UVentilatorController::SilenceAlarms(float Seconds)
{
	// Pressing Silence again while silenced also acknowledges whatever has been raised since.
	SilencedMask = IsSilenced() ? (SilencedMask | ActiveAlarms) : ActiveAlarms;
	SilenceRemaining = FMath::Max(0.f, Seconds);
	if (!IsSilenced())
	{
		SilencedMask = EVentAlarm::None;
	}
	OnSilenceChanged.Broadcast(IsSilenced()); // always, so a restarted countdown refreshes the UI
	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("AlarmSilence"), TEXT("Silenced"), NAME_None, SilenceRemaining, (float)static_cast<int32>(ActiveAlarms));
	}
}

EVentAlarmPriority UVentilatorController::GetAlarmPriority(EVentAlarm Alarms)
{
	if (EnumHasAnyFlags(Alarms, EVentAlarm::Disconnect | EVentAlarm::HighPressure))
	{
		return EVentAlarmPriority::High;
	}
	if (EnumHasAnyFlags(Alarms, EVentAlarm::LowTidalVolume | EVentAlarm::LowPressure))
	{
		return EVentAlarmPriority::Medium;
	}
	return EVentAlarmPriority::None;
}

EVentAlarmPriority UVentilatorController::GetAlarmPriorityForMask(int32 AlarmMask)
{
	return GetAlarmPriority(static_cast<EVentAlarm>(static_cast<uint8>(AlarmMask)));
}

EVentAlarmPriority UVentilatorController::GetHighestAlarmPriority() const
{
	const EVentAlarmPriority P = GetAlarmPriority(ActiveAlarms);
	if (P == EVentAlarmPriority::None && State == EVentState::Standby)
	{
		return EVentAlarmPriority::Low; // advisory: powered but not ventilating
	}
	return P;
}

// ---------------------------------------------------------------------------------------------------------------------
// Settings

void UVentilatorController::LogSetting(const TCHAR* Name, float Value)
{
	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("VentSetting"), Name, NAME_None, Value);
	}
}

void UVentilatorController::SetPressureControl(bool bPressureControl)
{
	const EVentMode NewMode = bPressureControl ? EVentMode::PressureControl : EVentMode::VolumeControl;
	if (NewMode != Model.Set.Mode)
	{
		Model.Set.Mode = NewMode;
		LogSetting(bPressureControl ? TEXT("Mode=PC") : TEXT("Mode=VC"), 0.f);
		RecordLearnerAction(EVentLearnerAction::SwitchMode);
	}
}

void UVentilatorController::SetTidalVolume(float mL)
{
	const float Old = Model.Set.TidalVolume_mL;
	Model.Set.TidalVolume_mL = VentClamp::TidalVolume(mL);
	LogSetting(TEXT("TidalVolume_mL"), Model.Set.TidalVolume_mL);
	if (mL != Old) RecordLearnerAction(mL > Old ? EVentLearnerAction::IncreaseTidalVolume : EVentLearnerAction::DecreaseTidalVolume);
}

void UVentilatorController::SetInspPressure(float cmH2O)
{
	const float Old = Model.Set.InspPressure_cmH2O;
	Model.Set.InspPressure_cmH2O = VentClamp::Pressure(cmH2O);
	LogSetting(TEXT("InspPressure_cmH2O"), Model.Set.InspPressure_cmH2O);
	if (cmH2O != Old) RecordLearnerAction(cmH2O > Old ? EVentLearnerAction::IncreaseInspPressure : EVentLearnerAction::DecreaseInspPressure);
}

void UVentilatorController::SetPEEP(float cmH2O)
{
	const float Old = Model.Set.PEEP_cmH2O;
	Model.Set.PEEP_cmH2O = VentClamp::Pressure(cmH2O);
	LogSetting(TEXT("PEEP_cmH2O"), Model.Set.PEEP_cmH2O);
	if (cmH2O != Old) RecordLearnerAction(cmH2O > Old ? EVentLearnerAction::IncreasePEEP : EVentLearnerAction::DecreasePEEP);
}

void UVentilatorController::SetRespRate(float bpm)
{
	const float Old = Model.Set.RespRate_bpm;
	Model.Set.RespRate_bpm = VentClamp::RespRate(bpm);
	LogSetting(TEXT("RespRate_bpm"), Model.Set.RespRate_bpm);
	if (bpm != Old) RecordLearnerAction(bpm > Old ? EVentLearnerAction::IncreaseRate : EVentLearnerAction::DecreaseRate);
}

void UVentilatorController::SetCircuitConnected(bool bConnected)
{
	if (bConnected == Model.bCircuitConnected)
	{
		return;
	}
	Model.bCircuitConnected = bConnected;
	Tracker.ResetCurrentBreath(); // so the alarm reflects the disconnect within one breath

	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("Circuit"), bConnected ? TEXT("Connected") : TEXT("Disconnected"));
	}
	if (bConnected)
	{
		RecordLearnerAction(EVentLearnerAction::ReconnectCircuit);
	}
}

void UVentilatorController::SetCompliance(float mL_per_cmH2O)
{
	Model.Lung.Compliance_mL_per_cmH2O = FMath::Max(1.f, mL_per_cmH2O);
}

void UVentilatorController::SetResistance(float cmH2O_per_L_s)
{
	Model.Lung.Resistance_cmH2O_per_L_s = FMath::Max(0.1f, cmH2O_per_L_s);
}

void UVentilatorController::SetLeakFraction(float Fraction)
{
	Model.Lung.LeakFraction = FMath::Clamp(Fraction, 0.f, 1.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Pending settings

void UVentilatorController::MarkPending(EPendingField F)
{
	PendingMask |= static_cast<uint8>(F);
	OnPendingChanged.Broadcast();
}

// Each Propose* clears its field instead when the proposal equals the applied value, so "pending" always means "will change".
void UVentilatorController::ProposeMode(bool bPressureControl)
{
	PendingSet.Mode = bPressureControl ? EVentMode::PressureControl : EVentMode::VolumeControl;
	if (PendingSet.Mode == Model.Set.Mode)
	{
		PendingMask &= ~static_cast<uint8>(EPendingField::Mode);
		OnPendingChanged.Broadcast();
		return;
	}
	MarkPending(EPendingField::Mode);
}

void UVentilatorController::ProposeTidalVolume(float mL)
{
	PendingSet.TidalVolume_mL = VentClamp::TidalVolume(mL);
	if (PendingSet.TidalVolume_mL == Model.Set.TidalVolume_mL)
	{
		PendingMask &= ~static_cast<uint8>(EPendingField::TidalVolume);
		OnPendingChanged.Broadcast();
		return;
	}
	MarkPending(EPendingField::TidalVolume);
}

void UVentilatorController::ProposeInspPressure(float cmH2O)
{
	PendingSet.InspPressure_cmH2O = VentClamp::Pressure(cmH2O);
	if (PendingSet.InspPressure_cmH2O == Model.Set.InspPressure_cmH2O)
	{
		PendingMask &= ~static_cast<uint8>(EPendingField::InspPressure);
		OnPendingChanged.Broadcast();
		return;
	}
	MarkPending(EPendingField::InspPressure);
}

void UVentilatorController::ProposePEEP(float cmH2O)
{
	PendingSet.PEEP_cmH2O = VentClamp::Pressure(cmH2O);
	if (PendingSet.PEEP_cmH2O == Model.Set.PEEP_cmH2O)
	{
		PendingMask &= ~static_cast<uint8>(EPendingField::PEEP);
		OnPendingChanged.Broadcast();
		return;
	}
	MarkPending(EPendingField::PEEP);
}

void UVentilatorController::ProposeRespRate(float bpm)
{
	PendingSet.RespRate_bpm = VentClamp::RespRate(bpm);
	if (PendingSet.RespRate_bpm == Model.Set.RespRate_bpm)
	{
		PendingMask &= ~static_cast<uint8>(EPendingField::RespRate);
		OnPendingChanged.Broadcast();
		return;
	}
	MarkPending(EPendingField::RespRate);
}

void UVentilatorController::ConfirmPending()
{
	// Copy and clear first so a listener reacting to a Set* side effect sees a consistent "nothing pending" state.
	const uint8 Mask = PendingMask;
	const FVentSettings P = PendingSet;
	PendingMask = 0;

	auto Has = [Mask](EPendingField F) { return (Mask & static_cast<uint8>(F)) != 0; };
	if (Has(EPendingField::Mode))         SetPressureControl(P.Mode == EVentMode::PressureControl); // mode first, as on the device
	if (Has(EPendingField::TidalVolume))  SetTidalVolume(P.TidalVolume_mL);
	if (Has(EPendingField::InspPressure)) SetInspPressure(P.InspPressure_cmH2O);
	if (Has(EPendingField::PEEP))         SetPEEP(P.PEEP_cmH2O);
	if (Has(EPendingField::RespRate))     SetRespRate(P.RespRate_bpm);

	if (Mask != 0)
	{
		if (UMedXRSessionLogger* Logger = GetLogger())
		{
			Logger->LogEvent(TEXT("VentPending"), TEXT("Confirm"), NAME_None, (float)Mask);
		}
	}
	OnPendingChanged.Broadcast();
}

void UVentilatorController::CancelPending()
{
	if (PendingMask != 0)
	{
		if (UMedXRSessionLogger* Logger = GetLogger())
		{
			Logger->LogEvent(TEXT("VentPending"), TEXT("Cancel"), NAME_None, (float)PendingMask);
		}
	}
	PendingMask = 0;
	OnPendingChanged.Broadcast();
}

bool UVentilatorController::GetPendingPressureControl() const
{
	return (IsModePending() ? PendingSet.Mode : Model.Set.Mode) == EVentMode::PressureControl;
}

float UVentilatorController::GetPendingTidalVolume() const
{
	return IsTidalVolumePending() ? PendingSet.TidalVolume_mL : Model.Set.TidalVolume_mL;
}

float UVentilatorController::GetPendingInspPressure() const
{
	return IsInspPressurePending() ? PendingSet.InspPressure_cmH2O : Model.Set.InspPressure_cmH2O;
}

float UVentilatorController::GetPendingPEEP() const
{
	return IsPEEPPending() ? PendingSet.PEEP_cmH2O : Model.Set.PEEP_cmH2O;
}

float UVentilatorController::GetPendingRespRate() const
{
	return IsRespRatePending() ? PendingSet.RespRate_bpm : Model.Set.RespRate_bpm;
}

void UVentilatorController::AdjustMode(bool bPressureControl)
{
	if (bRequireConfirm) ProposeMode(bPressureControl); else SetPressureControl(bPressureControl);
}

void UVentilatorController::AdjustTidalVolume(float mL)
{
	if (bRequireConfirm) ProposeTidalVolume(mL); else SetTidalVolume(mL);
}

void UVentilatorController::AdjustInspPressure(float cmH2O)
{
	if (bRequireConfirm) ProposeInspPressure(cmH2O); else SetInspPressure(cmH2O);
}

void UVentilatorController::AdjustPEEP(float cmH2O)
{
	if (bRequireConfirm) ProposePEEP(cmH2O); else SetPEEP(cmH2O);
}

void UVentilatorController::AdjustRespRate(float bpm)
{
	if (bRequireConfirm) ProposeRespRate(bpm); else SetRespRate(bpm);
}

void UVentilatorController::AdjustPrimary(float Value)
{
	if (GetPendingPressureControl())
	{
		AdjustInspPressure(Value);
	}
	else
	{
		AdjustTidalVolume(Value);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Scenario

void UVentilatorController::StartScenario(UVentScenarioDefinition* Scenario)
{
	if (!ensureMsgf(Scenario, TEXT("StartScenario called with null scenario")))
	{
		return;
	}

	ActiveScenario = Scenario;
	SetCompliance(Scenario->InitialCompliance_mL_per_cmH2O);
	SetResistance(Scenario->InitialResistance_cmH2O_per_L_s);
	SetLeakFraction(0.f);
	ReferenceCompliance = Model.Lung.Compliance_mL_per_cmH2O;

	ScenarioStartTime = SimTime;
	NextScenarioEvent = 0;
	ExpectedResponses = 0;
	CorrectResponses = 0;
	Pending.Reset();

	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("ScenarioStart"), Scenario->Title.ToString());
	}
	if (State == EVentState::Off)
	{
		TryTransition(EVentState::Standby, TEXT("ScenarioStart"));
	}
	if (State == EVentState::Standby)
	{
		TryTransition(EVentState::Ventilating, TEXT("ScenarioStart"));
	}
}

void UVentilatorController::UpdateScenario()
{
	if (!ActiveScenario)
	{
		return;
	}

	const float T = SimTime - ScenarioStartTime;
	UMedXRSessionLogger* Logger = GetLogger();

	while (ActiveScenario->Events.IsValidIndex(NextScenarioEvent) && ActiveScenario->Events[NextScenarioEvent].TimeSeconds <= T)
	{
		const FVentScenarioEvent& E = ActiveScenario->Events[NextScenarioEvent];
		switch (E.Type)
		{
		case EVentScenarioEventType::SetCompliance:     SetCompliance(E.Value); break;
		case EVentScenarioEventType::SetResistance:     SetResistance(E.Value); break;
		case EVentScenarioEventType::SetLeakFraction:   SetLeakFraction(E.Value); break;
		case EVentScenarioEventType::DisconnectCircuit: SetCircuitConnected(false); break;
		}

		if (Logger)
		{
			Logger->LogEvent(TEXT("ScenarioEvent"), E.Description.ToString(), *StaticEnum<EVentScenarioEventType>()->GetNameStringByValue((int64)E.Type), E.Value);
		}
		if (E.AcceptableResponses.Num() > 0)
		{
			FPendingResponse& P = Pending.AddDefaulted_GetRef();
			P.EventIndex = NextScenarioEvent;
			P.Acceptable = E.AcceptableResponses;
			P.RaisedAt = T;
			P.Deadline = T + E.ResponseWindowSeconds;
			++ExpectedResponses;
		}
		++NextScenarioEvent;
	}

	for (int32 i = Pending.Num() - 1; i >= 0; --i)
	{
		if (T > Pending[i].Deadline)
		{
			if (Logger)
			{
				Logger->LogError(TEXT("ScenarioMissed"), FString::Printf(TEXT("Event %d"), Pending[i].EventIndex + 1), TEXT("Timeout"));
			}
			Pending.RemoveAt(i);
		}
	}

	if (!ActiveScenario->Events.IsValidIndex(NextScenarioEvent) && Pending.Num() == 0)
	{
		if (Logger)
		{
			Logger->LogEvent(TEXT("ScenarioComplete"), ActiveScenario->Title.ToString(), NAME_None, (float)CorrectResponses, (float)ExpectedResponses);
		}
		OnScenarioFinished.Broadcast(CorrectResponses, ExpectedResponses);
		ActiveScenario = nullptr;
	}
}

void UVentilatorController::RecordLearnerAction(EVentLearnerAction Action)
{
	if (!ActiveScenario || Action == EVentLearnerAction::None)
	{
		return;
	}
	const float T = SimTime - ScenarioStartTime;
	for (int32 i = 0; i < Pending.Num(); ++i)
	{
		if (Pending[i].Acceptable.Contains(Action))
		{
			++CorrectResponses;
			if (UMedXRSessionLogger* Logger = GetLogger())
			{
				Logger->LogEvent(TEXT("ScenarioResponse"), StaticEnum<EVentLearnerAction>()->GetNameStringByValue((int64)Action),
					NAME_None, T - Pending[i].RaisedAt);
			}
			Pending.RemoveAt(i);
			return;
		}
	}
}
