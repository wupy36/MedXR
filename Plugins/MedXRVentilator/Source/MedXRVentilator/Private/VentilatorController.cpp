#include "VentilatorController.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "MedXRVentSettings.h"
#include "MedXRVentilator.h"
#include "Telemetry/MedXRSessionLogger.h"

#define LOCTEXT_NAMESPACE "VentController"

namespace VentClamp
{
	// Shared by Apply and Propose so a proposed value is exactly what confirming will apply.
	float Setting(EVentSetting S, float V)
	{
		switch (S)
		{
		case EVentSetting::TidalVolume:     return FMath::Max(0.f, V);
		case EVentSetting::InspPressure:
		case EVentSetting::PEEP:            return FMath::Max(0.f, V);
		case EVentSetting::PressureSupport: return FMath::Clamp(V, 0.f, 60.f);
		case EVentSetting::RespRate:        return FMath::Clamp(V, 1.f, 80.f);
		case EVentSetting::Oxygen:          return FMath::Clamp(V, 21.f, 100.f);
		case EVentSetting::InspTime:        return FMath::Clamp(V, 0.1f, 10.f);
		case EVentSetting::FlowTrigger:     return FMath::Clamp(V, 0.1f, 20.f);
		case EVentSetting::ETS:             default: return FMath::Clamp(V, 1.f, 90.f);
		}
	}

	const TCHAR* LogName(EVentSetting S)
	{
		switch (S)
		{
		case EVentSetting::TidalVolume:     return TEXT("TidalVolume_mL");
		case EVentSetting::InspPressure:    return TEXT("InspPressure_cmH2O");
		case EVentSetting::PressureSupport: return TEXT("PressureSupport_cmH2O");
		case EVentSetting::RespRate:        return TEXT("RespRate_bpm");
		case EVentSetting::PEEP:            return TEXT("PEEP_cmH2O");
		case EVentSetting::Oxygen:          return TEXT("Oxygen_pct");
		case EVentSetting::InspTime:        return TEXT("InspTime_s");
		case EVentSetting::FlowTrigger:     return TEXT("FlowTrigger_L_min");
		case EVentSetting::ETS:             default: return TEXT("ETS_pct");
		}
	}

	/** G5 name and unit, for the Events window. */
	FText EventName(EVentSetting S)
	{
		switch (S)
		{
		case EVentSetting::TidalVolume:     return LOCTEXT("EvVt", "Vt");
		case EVentSetting::InspPressure:    return LOCTEXT("EvPcontrol", "Pcontrol");
		case EVentSetting::PressureSupport: return LOCTEXT("EvPsupport", "Psupport");
		case EVentSetting::RespRate:        return LOCTEXT("EvRate", "Rate");
		case EVentSetting::PEEP:            return LOCTEXT("EvPEEP", "PEEP/CPAP");
		case EVentSetting::Oxygen:          return LOCTEXT("EvOxygen", "Oxygen");
		case EVentSetting::InspTime:        return LOCTEXT("EvTI", "TI");
		case EVentSetting::FlowTrigger:     return LOCTEXT("EvTrigger", "Flowtrigger");
		case EVentSetting::ETS:             default: return LOCTEXT("EvETS", "ETS");
		}
	}

	FText AlarmName(EVentAlarm A)
	{
		switch (A)
		{
		case EVentAlarm::Disconnect:       return LOCTEXT("AlDisconnect", "Disconnection");
		case EVentAlarm::HighPressure:     return LOCTEXT("AlHighP", "High pressure");
		case EVentAlarm::LowPressure:      return LOCTEXT("AlLowP", "Low pressure");
		case EVentAlarm::LowTidalVolume:   return LOCTEXT("AlLowVt", "Low tidal volume");
		case EVentAlarm::HighTidalVolume:  return LOCTEXT("AlHighVt", "High tidal volume");
		case EVentAlarm::Apnea:            return LOCTEXT("AlApnea", "Apnea");
		case EVentAlarm::LowMinuteVolume:  return LOCTEXT("AlLowMV", "Low minute volume");
		case EVentAlarm::HighMinuteVolume: return LOCTEXT("AlHighMV", "High minute volume");
		case EVentAlarm::HighRate:         return LOCTEXT("AlHighF", "High frequency");
		case EVentAlarm::LowRate:          return LOCTEXT("AlLowF", "Low frequency");
		default:                           return FText::GetEmpty();
		}
	}

	FText ModeName(EVentMode M)
	{
		switch (M)
		{
		case EVentMode::VolumeControl:   return LOCTEXT("MdSCMV", "(S)CMV");
		case EVentMode::PressureControl: return LOCTEXT("MdPCMV", "P-CMV");
		case EVentMode::SIMV:            return LOCTEXT("MdSIMV", "SIMV");
		case EVentMode::PSIMV:           return LOCTEXT("MdPSIMV", "P-SIMV");
		case EVentMode::SPONT:           default: return LOCTEXT("MdSPONT", "SPONT");
		}
	}

	FText Num(float V)
	{
		FNumberFormattingOptions Opt;
		Opt.SetMaximumFractionalDigits(FMath::IsNearlyEqual(V, FMath::RoundToFloat(V), 0.001f) ? 0 : 1).SetUseGrouping(false);
		return FText::AsNumber(V, &Opt);
	}

	const EVentAlarm AllAlarms[] = {
		EVentAlarm::Disconnect, EVentAlarm::Apnea, EVentAlarm::HighPressure, EVentAlarm::LowMinuteVolume, EVentAlarm::LowTidalVolume,
		EVentAlarm::LowPressure, EVentAlarm::HighMinuteVolume, EVentAlarm::HighTidalVolume, EVentAlarm::HighRate, EVentAlarm::LowRate,
	};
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

	if (State != EVentState::Off)
	{
		OperatingTime += DeltaTime;
		if (IsO2Enrichment())
		{
			O2EnrichRemaining = FMath::Max(0.f, O2EnrichRemaining - DeltaTime);
			if (!IsO2Enrichment())
			{
				AddEvent(LOCTEXT("O2EnrichEnd", "O2 enrichment ended"));
			}
		}
		// The oxygen cell sees the delivered gas with a few seconds' lag.
		const float Target = IsO2Enrichment() ? 100.f : Model.Set.Oxygen_pct;
		MeasuredOxygen += (Target - MeasuredOxygen) * (1.f - FMath::Exp(-DeltaTime / 6.f));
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
		if (Latest.bInsp != bLastInsp)
		{
			bLastInsp = Latest.bInsp;
			OnCue.Broadcast(bLastInsp ? FName(MedXRCue::BreathInhale) : FName(MedXRCue::BreathExhale));
		}
		Samples[Head] = Latest;
		Head = (Head + 1) % Samples.Num();
		NumValid = FMath::Min(NumValid + 1, Samples.Num());
		Tracker.Accumulate(Latest);
		if (Latest.bBreathStart)
		{
			if (bHaveCurBreath)
			{
				FVentBreathRecord& B = Breaths.AddDefaulted_GetRef();
				B.Start = CurBreathStart;
				B.Duration = Latest.T - CurBreathStart;
				B.ExhaledVt_mL = Tracker.LastExhaledVt_mL;
				B.PeakPaw_cmH2O = Tracker.LastPeakPaw;
				B.bSpontaneous = bCurBreathSpont;
				B.bTriggered = bCurBreathTriggered;
				if (Breaths.Num() > BreathsAveraged)
				{
					Breaths.RemoveAt(0);
				}
			}
			bHaveCurBreath = true;
			CurBreathStart = Latest.T;
			LastBreathStart = Latest.T;
			bCurBreathSpont = Latest.bSpontaneous;
			bCurBreathTriggered = Latest.bTriggered;
		}
		Accum -= SimDt;
	}

	const bool bBreathEnded = Tracker.ConsumeBreathEnd();
	const bool bApnea = SimTime - LastBreathStart > Limits.ApneaTime_s;
	if (bBreathEnded || bApnea != bApneaActive)
	{
		bApneaActive = bApnea;
		EvaluateAlarms();
	}
	UpdateScenario();
}

void UVentilatorController::ResetBreathStats()
{
	Breaths.Reset();
	bHaveCurBreath = false;
	bApneaActive = false;
	LastBreathStart = SimTime;
	CurBreathStart = SimTime;
}

float UVentilatorController::BreathStatsSpan() const
{
	float Sum = 0.f;
	for (const FVentBreathRecord& B : Breaths)
	{
		Sum += B.Duration;
	}
	if (Breaths.Num() == 0 || Sum <= 0.f)
	{
		return 0.f;
	}
	// A breath running longer than the average (apnea, a slow patient) stretches the window, so the rate falls.
	const float Running = SimTime - CurBreathStart;
	return Sum + FMath::Max(0.f, Running - Sum / Breaths.Num());
}

float UVentilatorController::GetMeasuredRate() const
{
	const float Span = BreathStatsSpan();
	return Span > 0.f ? 60.f * Breaths.Num() / Span : 0.f;
}

float UVentilatorController::GetMeasuredSpontRate() const
{
	const float Span = BreathStatsSpan();
	int32 N = 0;
	for (const FVentBreathRecord& B : Breaths)
	{
		N += B.bSpontaneous ? 1 : 0;
	}
	return Span > 0.f ? 60.f * N / Span : 0.f;
}

float UVentilatorController::GetMeasuredMinuteVolume() const
{
	const float Span = BreathStatsSpan();
	float Sum = 0.f;
	for (const FVentBreathRecord& B : Breaths)
	{
		Sum += B.ExhaledVt_mL;
	}
	return Span > 0.f ? Sum * 0.001f * 60.f / Span : 0.f;
}

float UVentilatorController::GetMeasuredSpontMinuteVolume() const
{
	const float Span = BreathStatsSpan();
	float Sum = 0.f;
	for (const FVentBreathRecord& B : Breaths)
	{
		Sum += B.bSpontaneous ? B.ExhaledVt_mL : 0.f;
	}
	return Span > 0.f ? Sum * 0.001f * 60.f / Span : 0.f;
}

void UVentilatorController::AddEvent(const FText& Text, EVentAlarmPriority Priority)
{
	FVentEventEntry& E = EventLog.AddDefaulted_GetRef();
	E.Time = OperatingTime;
	E.Text = Text;
	E.Priority = Priority;
	if (EventLog.Num() > MaxEvents)
	{
		EventLog.RemoveAt(0);
	}
	++EventLogRevision;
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
		bApneaActive = false;
	}
	if (From == EVentState::Standby && To == EVentState::Ventilating)
	{
		Tracker = FVentAlarmTracker();
		Model.bStarted = false; // a fresh breath on start
		ResetBreathStats();
		AddEvent(LOCTEXT("EvStart", "Ventilation started"));
	}
	else if (To == EVentState::Standby && From != EVentState::Off)
	{
		AddEvent(LOCTEXT("EvStandby", "Standby: ventilation stopped"));
	}
	else if (From == EVentState::Off && To == EVentState::Standby)
	{
		OperatingTime = 0.f;
		AddEvent(LOCTEXT("EvPowerOn", "Power on: self-test passed"));
	}
	if (To == EVentState::Off)
	{
		O2EnrichRemaining = 0.f;
		MeasuredOxygen = 21.f;
		AddEvent(LOCTEXT("EvPowerOff", "Power off"));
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
	EVentAlarm NewAlarms = EVentAlarm::None;
	if (Breaths.Num() > 0)
	{
		// Per breath: the last breath's peak pressure and exhaled volume, against what that kind of breath should give.
		const FVentBreathRecord& Last = Breaths.Last();
		const EVentMode Mode = Model.Set.Mode;
		float ExpectedVt;
		if (Last.bSpontaneous)
		{
			ExpectedVt = ReferenceCompliance * Model.Set.PressureSupport_cmH2O;
		}
		else
		{
			ExpectedVt = VentMode::IsVolume(Mode) ? Model.Set.TidalVolume_mL : ReferenceCompliance * Model.Set.InspPressure_cmH2O;
		}
		NewAlarms |= Tracker.Evaluate(Limits, Model.Set, ExpectedVt);

		// Averaged: frequency and minute volume, once there are two breaths to average.
		if (Breaths.Num() >= 2)
		{
			const float F = GetMeasuredRate();
			const float MV = GetMeasuredMinuteVolume();
			if (F > Limits.HighRate_bpm)            NewAlarms |= EVentAlarm::HighRate;
			if (F < Limits.LowRate_bpm)             NewAlarms |= EVentAlarm::LowRate;
			if (MV > Limits.HighMinuteVolume_L_min) NewAlarms |= EVentAlarm::HighMinuteVolume;
			if (MV < Limits.LowMinuteVolume_L_min)  NewAlarms |= EVentAlarm::LowMinuteVolume;
		}
	}
	if (bApneaActive)
	{
		NewAlarms |= EVentAlarm::Apnea;
	}
	if (NewAlarms == ActiveAlarms)
	{
		return;
	}

	const EVentAlarm Raised = NewAlarms & ~ActiveAlarms;
	const EVentAlarm Cleared = ActiveAlarms & ~NewAlarms;
	ActiveAlarms = NewAlarms;

	UMedXRSessionLogger* Logger = GetLogger();
	for (const EVentAlarm A : VentClamp::AllAlarms)
	{
		const FText Name = VentClamp::AlarmName(A);
		if (EnumHasAnyFlags(Raised, A))
		{
			AddEvent(FText::Format(LOCTEXT("EvAlarmOn", "Alarm: {0}"), Name), GetAlarmPriority(A));
			if (Logger) Logger->LogEvent(TEXT("AlarmRaised"), Name.ToString(), NAME_None, Tracker.LastPeakPaw, Tracker.LastExhaledVt_mL);
		}
		if (EnumHasAnyFlags(Cleared, A))
		{
			AddEvent(FText::Format(LOCTEXT("EvAlarmOff", "Alarm cleared: {0}"), Name));
			if (Logger) Logger->LogEvent(TEXT("AlarmCleared"), Name.ToString(), NAME_None, Tracker.LastPeakPaw, Tracker.LastExhaledVt_mL);
		}
	}

	// A condition that was not active when the learner pressed Silence must be heard. Alarms have no hysteresis
	// (FVentAlarmTracker re-evaluates each breath), so a silenced condition flickering off and back on does not count.
	if (IsSilenced() && (Raised & ~SilencedMask) != EVentAlarm::None)
	{
		SetSilenceRemaining(0.f);
		if (Logger)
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
	if (Seconds > 0.f)
	{
		OnCue.Broadcast(MedXRCue::AlarmSilence);
	}
	if (!IsSilenced())
	{
		SilencedMask = EVentAlarm::None;
	}
	AddEvent(LOCTEXT("EvSilence", "Alarm silence"));
	OnSilenceChanged.Broadcast(IsSilenced()); // always, so a restarted countdown refreshes the UI
	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("AlarmSilence"), TEXT("Silenced"), NAME_None, SilenceRemaining, (float)static_cast<int32>(ActiveAlarms));
	}
}

EVentAlarmPriority UVentilatorController::GetAlarmPriority(EVentAlarm Alarms)
{
	if (EnumHasAnyFlags(Alarms, EVentAlarm::Disconnect | EVentAlarm::HighPressure | EVentAlarm::Apnea | EVentAlarm::LowMinuteVolume))
	{
		return EVentAlarmPriority::High;
	}
	if (Alarms != EVentAlarm::None)
	{
		return EVentAlarmPriority::Medium;
	}
	return EVentAlarmPriority::None;
}

EVentAlarmPriority UVentilatorController::GetAlarmPriorityForMask(int32 AlarmMask)
{
	return GetAlarmPriority(static_cast<EVentAlarm>(static_cast<uint16>(AlarmMask)));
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

void UVentilatorController::SetAlarmLimit(EVentAlarmLimit L, float Value)
{
	const FMedXRDialRange R = GetAlarmLimitRange(L);
	const float V = FMath::Clamp(Value, R.Min, R.Max);
	if (Limits.Value(L) == V)
	{
		return;
	}
	Limits.Value(L) = V;
	static const TCHAR* Names[] = { TEXT("Pressure low"), TEXT("Pressure high"), TEXT("Vt low"), TEXT("Vt high"), TEXT("ExpMinVol low"),
		TEXT("ExpMinVol high"), TEXT("fTotal low"), TEXT("fTotal high"), TEXT("Apnea time") };
	const TCHAR* Name = Names[FMath::Clamp(static_cast<int32>(L), 0, UE_ARRAY_COUNT(Names) - 1)];
	AddEvent(FText::Format(LOCTEXT("EvLimit", "Alarm limit {0}: {1}"), FText::FromString(Name), VentClamp::Num(V)));
	LogSetting(*FString::Printf(TEXT("AlarmLimit %s"), Name), V);
	if (State == EVentState::Ventilating || State == EVentState::Alarm)
	{
		EvaluateAlarms(); // a limit moved past the current value shows at once
	}
}

FMedXRDialRange UVentilatorController::GetAlarmLimitRange(EVentAlarmLimit L)
{
	switch (L)
	{
	case EVentAlarmLimit::PressureLow:  return { 2.f, 40.f, 1.f };
	case EVentAlarmLimit::PressureHigh: return { 15.f, 70.f, 1.f };
	case EVentAlarmLimit::VtLow:        return { 50.f, 1000.f, 10.f };
	case EVentAlarmLimit::VtHigh:       return { 200.f, 2000.f, 10.f };
	case EVentAlarmLimit::MinVolLow:    return { 0.5f, 20.f, 0.1f };
	case EVentAlarmLimit::MinVolHigh:   return { 2.f, 40.f, 0.5f };
	case EVentAlarmLimit::RateLow:      return { 2.f, 60.f, 1.f };
	case EVentAlarmLimit::RateHigh:     return { 10.f, 80.f, 1.f };
	case EVentAlarmLimit::ApneaTime:    default: return { 15.f, 60.f, 5.f };
	}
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

FMedXRDialRange UVentilatorController::GetSettingRange(EVentSetting S)
{
	const UMedXRVentSettings* D = GetDefault<UMedXRVentSettings>();
	switch (S)
	{
	case EVentSetting::TidalVolume:     return D->TidalVolumeRange;
	case EVentSetting::InspPressure:    return D->InspPressureRange;
	case EVentSetting::PressureSupport: return D->PressureSupportRange;
	case EVentSetting::RespRate:        return D->RespRateRange;
	case EVentSetting::PEEP:            return D->PEEPRange;
	case EVentSetting::Oxygen:          return D->OxygenRange;
	case EVentSetting::InspTime:        return D->InspTimeRange;
	case EVentSetting::FlowTrigger:     return D->FlowTriggerRange;
	case EVentSetting::ETS:             default: return D->ETSRange;
	}
}

void UVentilatorController::SetVentMode(EVentMode Mode)
{
	if (Mode != Model.Set.Mode)
	{
		AddEvent(FText::Format(LOCTEXT("EvMode", "Mode: {0} -> {1}"), VentClamp::ModeName(Model.Set.Mode), VentClamp::ModeName(Mode)));
		Model.Set.Mode = Mode;
		LogSetting(*FString::Printf(TEXT("Mode=%s"), *VentClamp::ModeName(Mode).ToString()), 0.f);
		RecordLearnerAction(EVentLearnerAction::SwitchMode);
	}
}

void UVentilatorController::SetPressureControl(bool bPressureControl)
{
	SetVentMode(bPressureControl ? EVentMode::PressureControl : EVentMode::VolumeControl);
}

void UVentilatorController::ApplySetting(EVentSetting S, float Value)
{
	const float Old = Model.Set.Value(S);
	const float New = VentClamp::Setting(S, Value);
	Model.Set.Value(S) = New;
	LogSetting(VentClamp::LogName(S), New);
	if (New == Old)
	{
		return;
	}
	AddEvent(FText::Format(LOCTEXT("EvSetting", "{0}: {1} -> {2}"), VentClamp::EventName(S), VentClamp::Num(Old), VentClamp::Num(New)));
	const bool bUp = New > Old;
	switch (S)
	{
	case EVentSetting::TidalVolume:  RecordLearnerAction(bUp ? EVentLearnerAction::IncreaseTidalVolume : EVentLearnerAction::DecreaseTidalVolume); break;
	case EVentSetting::InspPressure: RecordLearnerAction(bUp ? EVentLearnerAction::IncreaseInspPressure : EVentLearnerAction::DecreaseInspPressure); break;
	case EVentSetting::PEEP:         RecordLearnerAction(bUp ? EVentLearnerAction::IncreasePEEP : EVentLearnerAction::DecreasePEEP); break;
	case EVentSetting::RespRate:     RecordLearnerAction(bUp ? EVentLearnerAction::IncreaseRate : EVentLearnerAction::DecreaseRate); break;
	case EVentSetting::Oxygen:       RecordLearnerAction(bUp ? EVentLearnerAction::IncreaseOxygen : EVentLearnerAction::DecreaseOxygen); break;
	default: break;
	}
}

void UVentilatorController::SetTidalVolume(float mL)     { ApplySetting(EVentSetting::TidalVolume, mL); }
void UVentilatorController::SetInspPressure(float cmH2O) { ApplySetting(EVentSetting::InspPressure, cmH2O); }
void UVentilatorController::SetPEEP(float cmH2O)         { ApplySetting(EVentSetting::PEEP, cmH2O); }
void UVentilatorController::SetRespRate(float bpm)       { ApplySetting(EVentSetting::RespRate, bpm); }

void UVentilatorController::SetCircuitConnected(bool bConnected)
{
	if (bConnected == Model.bCircuitConnected)
	{
		return;
	}
	Model.bCircuitConnected = bConnected;
	OnCue.Broadcast(bConnected ? FName(MedXRCue::CircuitConnect) : FName(MedXRCue::CircuitDisconnect));
	Tracker.ResetCurrentBreath(); // so the alarm reflects the disconnect within one breath
	AddEvent(bConnected ? LOCTEXT("EvConnected", "Circuit connected") : LOCTEXT("EvDisconnected", "Circuit disconnected"));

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

void UVentilatorController::SetPatientEffort(float SpontRate_bpm, float Effort_cmH2O)
{
	Model.Lung.SpontRate_bpm = FMath::Clamp(SpontRate_bpm, 0.f, 60.f);
	Model.Lung.Effort_cmH2O = FMath::Clamp(Effort_cmH2O, 0.f, 30.f);
	if (UMedXRSessionLogger* Logger = GetLogger())
	{
		Logger->LogEvent(TEXT("PatientEffort"), TEXT("Set"), NAME_None, Model.Lung.SpontRate_bpm, Model.Lung.Effort_cmH2O);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tools and additions

void UVentilatorController::ToggleO2Enrichment(float Seconds)
{
	if (State == EVentState::Off)
	{
		return;
	}
	O2EnrichRemaining = IsO2Enrichment() ? 0.f : FMath::Max(0.f, Seconds);
	AddEvent(IsO2Enrichment() ? LOCTEXT("EvO2On", "O2 enrichment started (100%)") : LOCTEXT("EvO2Off", "O2 enrichment stopped"));
	LogSetting(TEXT("O2Enrichment"), O2EnrichRemaining);
}

void UVentilatorController::ManualBreath()
{
	if (State != EVentState::Ventilating && State != EVentState::Alarm)
	{
		return;
	}
	Model.RequestManualBreath();
	AddEvent(LOCTEXT("EvManual", "Manual breath"));
	LogSetting(TEXT("ManualBreath"), 1.f);
}

void UVentilatorController::SetSigh(bool bOn)
{
	if (Model.Set.bSigh != bOn)
	{
		Model.Set.bSigh = bOn;
		AddEvent(bOn ? LOCTEXT("EvSighOn", "Sigh on") : LOCTEXT("EvSighOff", "Sigh off"));
		LogSetting(TEXT("Sigh"), bOn ? 1.f : 0.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Pending settings

// Each Propose clears its field instead when the proposal equals the applied value, so "pending" always means "will change".
void UVentilatorController::ProposeVentMode(EVentMode Mode)
{
	PendingSet.Mode = Mode;
	if (Mode == Model.Set.Mode)
	{
		PendingMask &= ~ModeBit;
	}
	else
	{
		PendingMask |= ModeBit;
	}
	OnPendingChanged.Broadcast();
}

void UVentilatorController::ProposeSetting(EVentSetting S, float Value)
{
	PendingSet.Value(S) = VentClamp::Setting(S, Value);
	if (PendingSet.Value(S) == Model.Set.Value(S))
	{
		PendingMask &= ~SettingBit(S);
	}
	else
	{
		PendingMask |= SettingBit(S);
	}
	OnPendingChanged.Broadcast();
}

void UVentilatorController::ProposeMode(bool bPressureControl)     { ProposeVentMode(bPressureControl ? EVentMode::PressureControl : EVentMode::VolumeControl); }
void UVentilatorController::ProposeTidalVolume(float mL)           { ProposeSetting(EVentSetting::TidalVolume, mL); }
void UVentilatorController::ProposeInspPressure(float cmH2O)       { ProposeSetting(EVentSetting::InspPressure, cmH2O); }
void UVentilatorController::ProposePEEP(float cmH2O)               { ProposeSetting(EVentSetting::PEEP, cmH2O); }
void UVentilatorController::ProposeRespRate(float bpm)             { ProposeSetting(EVentSetting::RespRate, bpm); }

void UVentilatorController::ConfirmPending()
{
	// Copy and clear first so a listener reacting to a Set side effect sees a consistent "nothing pending" state.
	const uint16 Mask = PendingMask;
	const FVentSettings P = PendingSet;
	PendingMask = 0;

	if (Mask & ModeBit)
	{
		SetVentMode(P.Mode); // mode first, as on the device
	}
	for (int32 K = 0; K < static_cast<int32>(EVentSetting::Count); ++K)
	{
		const EVentSetting S = static_cast<EVentSetting>(K);
		if (Mask & SettingBit(S))
		{
			ApplySetting(S, P.Value(S));
		}
	}

	if (Mask != 0)
	{
		OnCue.Broadcast(MedXRCue::SettingConfirm);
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

bool UVentilatorController::GetPendingPressureControl() const { return VentMode::IsPressure(GetPendingMode()); }
float UVentilatorController::GetPendingTidalVolume() const    { return GetPendingSetting(EVentSetting::TidalVolume); }
float UVentilatorController::GetPendingInspPressure() const   { return GetPendingSetting(EVentSetting::InspPressure); }
float UVentilatorController::GetPendingPEEP() const           { return GetPendingSetting(EVentSetting::PEEP); }
float UVentilatorController::GetPendingRespRate() const       { return GetPendingSetting(EVentSetting::RespRate); }

void UVentilatorController::AdjustVentMode(EVentMode Mode)
{
	if (bRequireConfirm) ProposeVentMode(Mode); else SetVentMode(Mode);
}

void UVentilatorController::AdjustSetting(EVentSetting S, float Value)
{
	if (bRequireConfirm) ProposeSetting(S, Value); else ApplySetting(S, Value);
}

void UVentilatorController::AdjustMode(bool bPressureControl) { AdjustVentMode(bPressureControl ? EVentMode::PressureControl : EVentMode::VolumeControl); }
void UVentilatorController::AdjustTidalVolume(float mL)       { AdjustSetting(EVentSetting::TidalVolume, mL); }
void UVentilatorController::AdjustInspPressure(float cmH2O)   { AdjustSetting(EVentSetting::InspPressure, cmH2O); }
void UVentilatorController::AdjustPEEP(float cmH2O)           { AdjustSetting(EVentSetting::PEEP, cmH2O); }
void UVentilatorController::AdjustRespRate(float bpm)         { AdjustSetting(EVentSetting::RespRate, bpm); }

void UVentilatorController::AdjustPrimary(float Value)
{
	const EVentMode M = GetPendingMode();
	AdjustSetting(M == EVentMode::SPONT ? EVentSetting::PressureSupport
		: VentMode::IsPressure(M) ? EVentSetting::InspPressure : EVentSetting::TidalVolume, Value);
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
	OnCue.Broadcast(MedXRCue::ScenarioStart);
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
		case EVentScenarioEventType::SetSpontaneousRate:
			SetPatientEffort(E.Value, Model.Lung.Effort_cmH2O > 0.f ? Model.Lung.Effort_cmH2O : 5.f);
			break;
		case EVentScenarioEventType::SetPatientEffort:  SetPatientEffort(Model.Lung.SpontRate_bpm, E.Value); break;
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

#undef LOCTEXT_NAMESPACE
