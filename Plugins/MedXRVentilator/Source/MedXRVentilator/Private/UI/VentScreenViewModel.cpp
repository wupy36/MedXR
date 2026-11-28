#include "UI/VentScreenViewModel.h"

#define LOCTEXT_NAMESPACE "VentScreen"

namespace VentScreenText
{
	FText Number(float Value, int32 Decimals = 0)
	{
		FNumberFormattingOptions Opt;
		Opt.SetMinimumFractionalDigits(Decimals).SetMaximumFractionalDigits(Decimals).SetUseGrouping(false);
		return FText::AsNumber(Value, &Opt);
	}

	/** A setpoint value. Bare number: UMedXRVitalReadout adds the "set" prefix. */
	FText Set(float Value, int32 Decimals = 0)
	{
		return Number(Value, Decimals);
	}

	const FText& Dash()
	{
		static const FText D = FText::FromString(TEXT("--"));
		return D;
	}

	FText Mode(bool bPC)
	{
		return bPC ? LOCTEXT("ModePC", "PC") : LOCTEXT("ModeVC", "VC");
	}

	FText State(EVentState S)
	{
		switch (S)
		{
		case EVentState::Off:         return LOCTEXT("StateOff", "OFF");
		case EVentState::Standby:     return LOCTEXT("StateStandby", "STANDBY");
		case EVentState::Ventilating: return LOCTEXT("StateVent", "VENTILATING");
		case EVentState::Alarm:       return LOCTEXT("StateAlarm", "ALARM");
		}
		return FText::GetEmpty();
	}

	FText Clock(float Seconds)
	{
		const int32 S = FMath::CeilToInt(FMath::Max(0.f, Seconds));
		return FText::FromString(FString::Printf(TEXT("%d:%02d"), S / 60, S % 60));
	}
}

UVentScreenViewModel::UVentScreenViewModel()
{
	Alarm        = CreateDefaultSubobject<UMedXRAlarmViewModel>(TEXT("Alarm"));
	PeakPressure = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("PeakPressure"));
	PEEP         = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("PEEP"));
	TidalVolume  = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("TidalVolume"));
	RespRate     = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("RespRate"));
	MinuteVolume = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("MinuteVolume"));
	InspPressure = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("InspPressure"));

	Title = LOCTEXT("Title", "Ventilator");

	// Labels and units never change. Set the fields directly: no listeners exist yet.
	auto Init = [](UMedXRVitalViewModel* V, const FText& Label, const FText& Unit)
	{
		V->SetLabel(Label);
		V->SetUnit(Unit);
		V->SetValue(VentScreenText::Dash());
	};
	Init(PeakPressure, LOCTEXT("Ppeak", "Ppeak"), LOCTEXT("cmH2O", "cmH2O"));
	Init(PEEP,         LOCTEXT("PEEP", "PEEP"), LOCTEXT("cmH2O", "cmH2O"));
	Init(TidalVolume,  LOCTEXT("VT", "VT"), LOCTEXT("mL", "mL"));
	Init(RespRate,     LOCTEXT("RR", "RR"), LOCTEXT("bpm", "bpm"));
	Init(MinuteVolume, LOCTEXT("MV", "MV"), LOCTEXT("Lmin", "L/min"));
	Init(InspPressure, LOCTEXT("Pinsp", "Pinsp"), LOCTEXT("cmH2O", "cmH2O"));

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		Alarm->OnSilence.AddUObject(this, &UVentScreenViewModel::Silence);
	}
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetVitals() const
{
	return { PeakPressure, PEEP, TidalVolume, RespRate, MinuteVolume, InspPressure };
}

void UVentScreenViewModel::SetController(UVentilatorController* InController)
{
	Unbind();
	Controller = InController;
	if (InController)
	{
		InController->OnPendingChanged.AddDynamic(this, &UVentScreenViewModel::HandlePendingChanged);
		InController->OnSilenceChanged.AddDynamic(this, &UVentScreenViewModel::HandleSilenceChanged);
		InController->OnAlarmsChanged.AddDynamic(this, &UVentScreenViewModel::HandleAlarmsChanged);
		InController->OnStateChanged.AddDynamic(this, &UVentScreenViewModel::HandleStateChanged);

		if (!TickerHandle.IsValid())
		{
			TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float Dt)
			{
				Poll(Dt);
				return true;
			}), 1.f / RefreshHz);
		}
	}
	else
	{
		StopTicker();
	}
	Poll(0.f);
}

void UVentScreenViewModel::Unbind()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->OnPendingChanged.RemoveDynamic(this, &UVentScreenViewModel::HandlePendingChanged);
		C->OnSilenceChanged.RemoveDynamic(this, &UVentScreenViewModel::HandleSilenceChanged);
		C->OnAlarmsChanged.RemoveDynamic(this, &UVentScreenViewModel::HandleAlarmsChanged);
		C->OnStateChanged.RemoveDynamic(this, &UVentScreenViewModel::HandleStateChanged);
	}
	Controller = nullptr;
}

void UVentScreenViewModel::StopTicker()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
}

void UVentScreenViewModel::DeinitializeViewModel()
{
	Unbind();
	StopTicker();
	Super::DeinitializeViewModel();
}

void UVentScreenViewModel::BeginDestroy()
{
	StopTicker();
	Super::BeginDestroy();
}

// ---------------------------------------------------------------------------------------------------------------------
// Commands

void UVentScreenViewModel::Confirm()
{
	UVentilatorController* C = Controller.Get();
	if (!C || !C->HasPending())
	{
		return;
	}
	// Remember what is about to be applied so those readouts show the teal "confirmed" check.
	const bool bMode = C->IsModePending();
	auto Mark = [this](EVital V, bool bPending) { if (bPending) ConfirmedRemaining[V] = ConfirmedSeconds; };
	Mark(VTidal, C->IsTidalVolumePending() || bMode);
	Mark(VInsp, C->IsInspPressurePending() || bMode);
	Mark(VPEEP, C->IsPEEPPending());
	Mark(VRate, C->IsRespRatePending());
	C->ConfirmPending(); // fires OnPendingChanged -> refresh
}

void UVentScreenViewModel::Cancel()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->CancelPending();
	}
}

void UVentScreenViewModel::Silence()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->SilenceAlarms(SilenceSeconds);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Controller events

void UVentScreenViewModel::HandlePendingChanged()               { Poll(0.f); }
void UVentScreenViewModel::HandleSilenceChanged(bool)            { RefreshAlarm(); }
void UVentScreenViewModel::HandleAlarmsChanged(int32)            { Poll(0.f); }
void UVentScreenViewModel::HandleStateChanged(EVentState, EVentState) { Poll(0.f); }

// ---------------------------------------------------------------------------------------------------------------------
// Refresh

EMedXRAlarmPriority UVentScreenViewModel::ToUIPriority(EVentAlarmPriority Priority)
{
	switch (Priority)
	{
	case EVentAlarmPriority::High:   return EMedXRAlarmPriority::High;
	case EVentAlarmPriority::Medium: return EMedXRAlarmPriority::Medium;
	case EVentAlarmPriority::Low:    return EMedXRAlarmPriority::Low;
	default:                         return EMedXRAlarmPriority::None;
	}
}

void UVentScreenViewModel::Poll(float DeltaSeconds)
{
	for (float& R : ConfirmedRemaining)
	{
		R = FMath::Max(0.f, R - DeltaSeconds);
	}
	RefreshStatus();
	RefreshAlarm();
	RefreshVitals();
}

void UVentScreenViewModel::RefreshStatus()
{
	const UVentilatorController* C = Controller.Get();
	if (!C)
	{
		SetStatus(FText::GetEmpty());
		SetbHasPending(false);
		return;
	}
	const FText Mode = C->IsModePending()
		? FText::Format(LOCTEXT("ModeChange", "{0} -> {1}"), VentScreenText::Mode(C->IsPressureControl()), VentScreenText::Mode(C->GetPendingPressureControl()))
		: VentScreenText::Mode(C->IsPressureControl());
	SetStatus(FText::Format(LOCTEXT("StatusFmt", "{0} · {1}"), VentScreenText::State(C->GetState()), Mode));
	SetbHasPending(C->HasPending());
}

void UVentScreenViewModel::RefreshAlarm()
{
	const UVentilatorController* C = Controller.Get();
	if (!C)
	{
		Alarm->SetPriority(EMedXRAlarmPriority::None);
		Alarm->SetbCanSilence(false);
		Alarm->SetbSilenced(false);
		return;
	}

	const EVentAlarm A = C->GetActiveAlarms();
	const int32 Ppeak = FMath::RoundToInt(C->GetLastPeakPressure());
	const int32 VTe = FMath::RoundToInt(C->GetLastExhaledVt());
	FText AlarmTitle, AlarmBody;
	// One banner: the most urgent condition. Disconnect explains LowPressure/LowVt, so it goes first.
	if (EnumHasAnyFlags(A, EVentAlarm::Disconnect))
	{
		AlarmTitle = LOCTEXT("AlarmDisconnect", "Circuit disconnected");
		AlarmBody = LOCTEXT("AlarmDisconnectBody", "No airway pressure. Check the circuit connection at the ventilator and the patient.");
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::HighPressure))
	{
		AlarmTitle = LOCTEXT("AlarmHighP", "High airway pressure");
		AlarmBody = FText::Format(LOCTEXT("AlarmHighPBody", "Ppeak {0} cmH2O. Check for a kinked tube or secretions, then lung compliance."), Ppeak);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::LowTidalVolume))
	{
		AlarmTitle = LOCTEXT("AlarmLowVt", "Low tidal volume");
		AlarmBody = FText::Format(LOCTEXT("AlarmLowVtBody", "VTe {0} mL. Check for a leak, then the settings."), VTe);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::LowPressure))
	{
		AlarmTitle = LOCTEXT("AlarmLowP", "Low airway pressure");
		AlarmBody = FText::Format(LOCTEXT("AlarmLowPBody", "Ppeak {0} cmH2O. Check the circuit for a leak."), Ppeak);
	}
	else if (C->GetState() == EVentState::Standby)
	{
		AlarmTitle = LOCTEXT("AdvisoryStandby", "Standby: not ventilating");
		AlarmBody = LOCTEXT("AdvisoryStandbyBody", "Confirm the settings, then press Start.");
	}

	if (C->IsSilenced() && A != EVentAlarm::None)
	{
		AlarmBody = FText::Format(LOCTEXT("SilencedFmt", "{0} Silenced for {1}."), AlarmBody, VentScreenText::Clock(C->GetSilenceRemaining()));
	}

	Alarm->SetPriority(ToUIPriority(C->GetHighestAlarmPriority()));
	Alarm->SetTitle(AlarmTitle);
	Alarm->SetBody(AlarmBody);
	Alarm->SetbCanSilence(A != EVentAlarm::None);
	Alarm->SetbSilenced(C->IsSilenced());
}

void UVentScreenViewModel::RefreshVitals()
{
	using namespace VentScreenText;
	const UVentilatorController* C = Controller.Get();
	if (!C)
	{
		for (UMedXRVitalViewModel* V : GetVitals())
		{
			V->SetValue(Dash());
			V->SetSetpoint(FText::GetEmpty());
			V->SetState(EMedXRVitalState::Normal);
		}
		return;
	}

	const FVentSettings& Applied = C->GetSettings();
	const bool bMeasuring = C->GetState() == EVentState::Ventilating || C->GetState() == EVentState::Alarm;
	const bool bPCNext = C->GetPendingPressureControl(); // the mode the screen is being set up for
	const bool bMode = C->IsModePending();
	const EVentAlarm A = C->GetActiveAlarms();

	auto StateFor = [this](EVital V, bool bPending, EVentAlarm Causes, EVentAlarm Active)
	{
		if (EnumHasAnyFlags(Active, Causes)) return EMedXRVitalState::Alarm; // safety wins over editing
		if (bPending)                        return EMedXRVitalState::Changed;
		if (ConfirmedRemaining[V] > 0.f)     return EMedXRVitalState::Confirmed;
		return EMedXRVitalState::Normal;
	};
	const EVentAlarm PressureCauses = EVentAlarm::HighPressure | EVentAlarm::LowPressure | EVentAlarm::Disconnect;
	const EVentAlarm VolumeCauses = EVentAlarm::LowTidalVolume | EVentAlarm::Disconnect;

	// Ppeak: measured.
	PeakPressure->SetValue(bMeasuring ? Number(C->GetLastPeakPressure()) : Dash());
	PeakPressure->SetState(StateFor(VPeak, false, PressureCauses, A));

	// PEEP: setting.
	PEEP->SetValue(Number(Applied.PEEP_cmH2O));
	PEEP->SetSetpoint(C->IsPEEPPending() ? Set(C->GetPendingPEEP()) : FText::GetEmpty());
	PEEP->SetState(StateFor(VPEEP, C->IsPEEPPending(), EVentAlarm::None, A));

	// VT: exhaled VT measured, with the set VT in volume control.
	const bool bVtPending = C->IsTidalVolumePending() || bMode; // a mode change changes what VT means: both primaries flag
	TidalVolume->SetValue(bMeasuring ? Number(C->GetLastExhaledVt()) : Dash());
	TidalVolume->SetSetpoint(bPCNext ? FText::GetEmpty() : Set(C->GetPendingTidalVolume()));
	TidalVolume->SetState(StateFor(VTidal, bVtPending, VolumeCauses, A));

	// RR: setting (no patient triggering in the model, so measured = set).
	RespRate->SetValue(Number(Applied.RespRate_bpm));
	RespRate->SetSetpoint(C->IsRespRatePending() ? Set(C->GetPendingRespRate()) : FText::GetEmpty());
	RespRate->SetState(StateFor(VRate, C->IsRespRatePending(), EVentAlarm::None, A));

	// MV: exhaled VT x RR.
	MinuteVolume->SetValue(bMeasuring ? Number(C->GetLastExhaledVt() * Applied.RespRate_bpm * 0.001f, 1) : Dash());
	MinuteVolume->SetState(StateFor(VMinute, false, VolumeCauses, A));

	// Pinsp: setting in pressure control; not used in volume control.
	const bool bPinspPending = C->IsInspPressurePending() || bMode;
	InspPressure->SetValue(C->IsPressureControl() ? Number(Applied.InspPressure_cmH2O) : Dash());
	InspPressure->SetSetpoint(bPCNext && (bPinspPending || !C->IsPressureControl()) ? Set(C->GetPendingInspPressure()) : FText::GetEmpty());
	InspPressure->SetState(StateFor(VInsp, bPinspPending, EVentAlarm::None, A));
}

// ---------------------------------------------------------------------------------------------------------------------
// Waveforms

bool UVentScreenViewModel::GetWaveformData(EMedXRWaveChannel Channel, FMedXRWaveformData& Out) const
{
	Out.Points.Reset();
	const UVentilatorController* C = Controller.Get();
	if (!C)
	{
		return false;
	}
	const float Window = FMath::Max(C->GetBufferSeconds(), KINDA_SMALL_NUMBER);
	const float Newest = C->GetLatestSample().T;
	const bool bPressure = Channel == EMedXRWaveChannel::Pressure;

	// Newest sample on the right edge; the trace scrolls left.
	float Peak = 0.f;
	C->ForEachSample([&](const FVentSample& S)
	{
		const float Y = bPressure ? S.Paw_cmH2O : S.Flow_L_s * 60.f;
		Out.Points.Emplace(1.f - (Newest - S.T) / Window, Y);
		Peak = FMath::Max(Peak, FMath::Abs(Y));
	});

	if (bPressure)
	{
		Out.MinValue = 0.f;
		Out.MaxValue = FMath::Max(40.f, FMath::CeilToFloat((Peak + 5.f) / 10.f) * 10.f);
		Out.Baseline = C->GetSettings().PEEP_cmH2O;
	}
	else
	{
		const float Range = FMath::Max(60.f, FMath::CeilToFloat((Peak + 5.f) / 20.f) * 20.f);
		Out.MinValue = -Range;
		Out.MaxValue = Range;
		Out.Baseline = 0.f;
	}
	return Out.Points.Num() > 1;
}

#undef LOCTEXT_NAMESPACE
