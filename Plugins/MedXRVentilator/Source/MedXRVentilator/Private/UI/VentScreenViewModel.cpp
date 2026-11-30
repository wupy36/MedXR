#include "UI/VentScreenViewModel.h"

#include "Sim/VentAlarms.h"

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

	/** Short form for the status line. */
	FText ModeShort(EVentMode M)
	{
		switch (M)
		{
		case EVentMode::VolumeControl:   return LOCTEXT("ModeVC", "VC");
		case EVentMode::PressureControl: return LOCTEXT("ModePC", "PC");
		case EVentMode::SIMV:            return LOCTEXT("ModeSIMVShort", "SIMV");
		case EVentMode::PSIMV:           return LOCTEXT("ModePSIMVShort", "P-SIMV");
		case EVentMode::SPONT:           default: return LOCTEXT("ModeSPONTShort", "SPONT");
		}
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

	FString ClockHMS(float Seconds)
	{
		const int32 S = FMath::FloorToInt(FMath::Max(0.f, Seconds));
		return FString::Printf(TEXT("%d:%02d:%02d"), S / 3600, (S / 60) % 60, S % 60);
	}

	/** Static description of each touchable item. */
	struct FVentItemInfo
	{
		FText Label;    // on the button
		FText FullName; // on the adjust panel
		FText Unit;
		int32 Decimals = 0;
	};

	FVentItemInfo Item(int32 Id)
	{
		FVentItemInfo I;
		if (VentItem::IsSetting(Id))
		{
			switch (static_cast<EVentSetting>(Id))
			{
			case EVentSetting::TidalVolume:     I = { LOCTEXT("Vt", "Vt"), LOCTEXT("VtFull", "Vt (tidal volume)"), LOCTEXT("ml", "ml") }; break;
			case EVentSetting::InspPressure:    I = { LOCTEXT("Pcontrol", "Pcontrol"), LOCTEXT("PcontrolFull", "Pcontrol (above PEEP)"), LOCTEXT("cmH2O", "cmH2O") }; break;
			case EVentSetting::PressureSupport: I = { LOCTEXT("Psupport", "Psupport"), LOCTEXT("PsupportFull", "Psupport (above PEEP)"), LOCTEXT("cmH2O", "cmH2O") }; break;
			case EVentSetting::RespRate:        I = { LOCTEXT("Rate", "Rate"), LOCTEXT("RateFull", "Rate (mandatory breaths)"), LOCTEXT("bmin", "b/min") }; break;
			case EVentSetting::PEEP:            I = { LOCTEXT("PEEP", "PEEP/CPAP"), LOCTEXT("PEEPFull", "PEEP/CPAP"), LOCTEXT("cmH2O", "cmH2O") }; break;
			case EVentSetting::Oxygen:          I = { LOCTEXT("OxygenCtl", "Oxygen"), LOCTEXT("OxygenFull", "Oxygen"), LOCTEXT("pct", "%") }; break;
			case EVentSetting::InspTime:        I = { LOCTEXT("TI", "TI"), LOCTEXT("TIFull", "TI (inspiratory time)"), LOCTEXT("s", "s"), 1 }; break;
			case EVentSetting::FlowTrigger:     I = { LOCTEXT("Trigger", "Flowtrigger"), LOCTEXT("TriggerFull", "Flowtrigger"), LOCTEXT("lmin", "l/min"), 1 }; break;
			case EVentSetting::ETS:             I = { LOCTEXT("ETS", "ETS"), LOCTEXT("ETSFull", "ETS (expiratory trigger)"), LOCTEXT("pctPeak", "% peak flow") }; break;
			default: break;
			}
		}
		else if (VentItem::IsLimit(Id))
		{
			const FText Low = LOCTEXT("LimLow", "low"), High = LOCTEXT("LimHigh", "high");
			switch (static_cast<EVentAlarmLimit>(Id - VentItem::FirstLimit))
			{
			case EVentAlarmLimit::PressureLow:  I = { Low, LOCTEXT("PLowFull", "Pressure low limit"), LOCTEXT("cmH2O", "cmH2O") }; break;
			case EVentAlarmLimit::PressureHigh: I = { High, LOCTEXT("PHighFull", "Pressure high limit"), LOCTEXT("cmH2O", "cmH2O") }; break;
			case EVentAlarmLimit::VtLow:        I = { Low, LOCTEXT("VtLowFull", "Vt low limit"), LOCTEXT("ml", "ml") }; break;
			case EVentAlarmLimit::VtHigh:       I = { High, LOCTEXT("VtHighFull", "Vt high limit"), LOCTEXT("ml", "ml") }; break;
			case EVentAlarmLimit::MinVolLow:    I = { Low, LOCTEXT("MVLowFull", "ExpMinVol low limit"), LOCTEXT("lmin", "l/min"), 1 }; break;
			case EVentAlarmLimit::MinVolHigh:   I = { High, LOCTEXT("MVHighFull", "ExpMinVol high limit"), LOCTEXT("lmin", "l/min"), 1 }; break;
			case EVentAlarmLimit::RateLow:      I = { Low, LOCTEXT("FLowFull", "fTotal low limit"), LOCTEXT("bmin", "b/min") }; break;
			case EVentAlarmLimit::RateHigh:     I = { High, LOCTEXT("FHighFull", "fTotal high limit"), LOCTEXT("bmin", "b/min") }; break;
			case EVentAlarmLimit::ApneaTime:    I = { LOCTEXT("ApneaShort", "Apnea"), LOCTEXT("ApneaFull", "Apnea time"), LOCTEXT("s", "s") }; break;
			default: break;
			}
		}
		else if (Id == VentItem::Height)
		{
			I = { LOCTEXT("Height", "Height"), LOCTEXT("HeightFull", "Patient height"), LOCTEXT("cm", "cm") };
		}
		return I;
	}

	FText ModeDescription(EVentMode M)
	{
		switch (M)
		{
		case EVentMode::VolumeControl:   return LOCTEXT("DescSCMV", "(S)CMV: every breath is a volume-controlled mandatory breath of Vt. A patient effort triggers the next breath early, so fTotal can be above Rate.");
		case EVentMode::PressureControl: return LOCTEXT("DescPCMV", "P-CMV: every breath is pressure-controlled at Pcontrol above PEEP for TI. Vt depends on the lung's compliance and resistance.");
		case EVentMode::SIMV:            return LOCTEXT("DescSIMV", "SIMV: volume-controlled mandatory breaths at Rate, synchronised with the patient. Breaths in between are spontaneous, supported by Psupport.");
		case EVentMode::PSIMV:           return LOCTEXT("DescPSIMV", "P-SIMV: pressure-controlled mandatory breaths at Rate, synchronised with the patient, and Psupport for the spontaneous breaths in between.");
		case EVentMode::SPONT:           default: return LOCTEXT("DescSPONT", "SPONT: the patient starts every breath; each gets Psupport (CPAP when 0) and ends on ETS. No mandatory breaths: watch for apnea.");
		}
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
	IERatio          = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("IERatio"));
	MeanPressure     = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("MeanPressure"));
	AutoPEEP         = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("AutoPEEP"));
	StaticCompliance = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("StaticCompliance"));
	InspResistance   = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("InspResistance"));
	Oxygen            = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("Oxygen"));
	SpontRate         = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("SpontRate"));
	SpontMinuteVolume = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("SpontMinuteVolume"));
	ExpTimeConstant   = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("ExpTimeConstant"));
	RapidShallow      = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("RapidShallow"));
	VtPerKg           = CreateDefaultSubobject<UMedXRVitalViewModel>(TEXT("VtPerKg"));

	Title = LOCTEXT("Title", "Ventilator");
	ModeName = ModeDisplayName(EVentMode::VolumeControl);
	PatientGroup = LOCTEXT("Adult", "Adult");

	// Labels and units never change. Set the fields directly: no listeners exist yet.
	auto Init = [](UMedXRVitalViewModel* V, const FText& Label, const FText& Unit)
	{
		V->SetLabel(Label);
		V->SetUnit(Unit);
		V->SetValue(VentScreenText::Dash());
	};
	// G5 parameter names and units (operator's manual, monitored parameters).
	Init(PeakPressure, LOCTEXT("Ppeak", "Ppeak"), LOCTEXT("cmH2O", "cmH2O"));
	Init(PEEP,         LOCTEXT("PEEP", "PEEP/CPAP"), LOCTEXT("cmH2O", "cmH2O"));
	Init(TidalVolume,  LOCTEXT("VTE", "VTE"), LOCTEXT("ml", "ml"));
	Init(RespRate,     LOCTEXT("fTotal", "fTotal"), LOCTEXT("bmin", "b/min"));
	Init(MinuteVolume, LOCTEXT("ExpMinVol", "ExpMinVol"), LOCTEXT("lmin", "l/min"));
	Init(InspPressure, LOCTEXT("Pinsp", "Pinsp"), LOCTEXT("cmH2O", "cmH2O"));
	Init(IERatio,          LOCTEXT("IE", "I:E"), FText::GetEmpty());
	Init(MeanPressure,     LOCTEXT("Pmean", "Pmean"), LOCTEXT("cmH2O", "cmH2O"));
	Init(AutoPEEP,         LOCTEXT("AutoPEEP", "AutoPEEP"), LOCTEXT("cmH2O", "cmH2O"));
	Init(StaticCompliance, LOCTEXT("Cstat", "Cstat"), LOCTEXT("mlcmH2O", "ml/cmH2O"));
	Init(InspResistance,   LOCTEXT("Rinsp", "Rinsp"), LOCTEXT("cmH2Ols", "cmH2O/l/s"));
	Init(Oxygen,            LOCTEXT("Oxygen", "Oxygen"), LOCTEXT("pct", "%"));
	Init(SpontRate,         LOCTEXT("fSpont", "fSpont"), LOCTEXT("bmin", "b/min"));
	Init(SpontMinuteVolume, LOCTEXT("MVSpont", "MVSpont"), LOCTEXT("lmin", "l/min"));
	Init(ExpTimeConstant,   LOCTEXT("RCexp", "RCexp"), LOCTEXT("s", "s"));
	Init(RapidShallow,      LOCTEXT("RSB", "RSB"), LOCTEXT("bminl", "1/(l*min)"));
	Init(VtPerKg,           LOCTEXT("VtIBW", "VTE/IBW"), LOCTEXT("mlkg", "ml/kg"));

	Items.Reserve(VentItem::Count);
	for (int32 K = 0; K < VentItem::Count; ++K)
	{
		UVentItemViewModel* I = CreateDefaultSubobject<UVentItemViewModel>(*FString::Printf(TEXT("Item%d"), K));
		const VentScreenText::FVentItemInfo Info = VentScreenText::Item(K);
		I->ItemId = K;
		Init(I, Info.Label, Info.Unit);
		Items.Add(I);
	}

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		Alarm->OnSilence.AddUObject(this, &UVentScreenViewModel::Silence);
	}
}

FText UVentScreenViewModel::ModeDisplayName(EVentMode Mode)
{
	switch (Mode)
	{
	case EVentMode::VolumeControl:   return LOCTEXT("G5ModeVC", "(S)CMV");
	case EVentMode::PressureControl: return LOCTEXT("G5ModePC", "P-CMV");
	case EVentMode::SIMV:            return LOCTEXT("G5ModeSIMV", "SIMV");
	case EVentMode::PSIMV:           return LOCTEXT("G5ModePSIMV", "P-SIMV");
	case EVentMode::SPONT:           default: return LOCTEXT("G5ModeSPONT", "SPONT");
	}
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetVitals() const
{
	return { PeakPressure, PEEP, TidalVolume, RespRate, MinuteVolume, InspPressure };
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetMainMonitoring() const
{
	return { PeakPressure, MinuteVolume, TidalVolume, RespRate, IERatio };
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetSecondaryMonitoring() const
{
	return { PEEP, MeanPressure, Oxygen, SpontRate };
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetAllMonitoring() const
{
	return { PeakPressure, MeanPressure, PEEP, AutoPEEP, TidalVolume, VtPerKg, MinuteVolume, SpontMinuteVolume,
		RespRate, SpontRate, IERatio, Oxygen, StaticCompliance, InspResistance, ExpTimeConstant, RapidShallow };
}

TArray<UMedXRVitalViewModel*> UVentScreenViewModel::GetControls() const
{
	const UVentilatorController* C = Controller.Get();
	const EVentMode M = C ? C->GetPendingMode() : EVentMode::VolumeControl;
	if (M == EVentMode::SPONT)
	{
		return { GetSettingItem(EVentSetting::PressureSupport), GetSettingItem(EVentSetting::PEEP), GetSettingItem(EVentSetting::Oxygen),
			GetSettingItem(EVentSetting::FlowTrigger) };
	}
	return { GetSettingItem(VentMode::IsPressure(M) ? EVentSetting::InspPressure : EVentSetting::TidalVolume), GetSettingItem(EVentSetting::RespRate),
		GetSettingItem(EVentSetting::PEEP), GetSettingItem(EVentSetting::Oxygen) };
}

float UVentScreenViewModel::GetIdealBodyWeightKg() const
{
	// Devine: 50 kg (men) / 45.5 kg (women) + 0.91 kg per cm above 152.4 cm.
	return FMath::Max(10.f, (bFemale ? 45.5f : 50.f) + 0.91f * (HeightCm - 152.4f));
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
	// Remember what is about to be applied so those readouts and buttons show "confirmed".
	const bool bMode = C->IsModePending();
	auto Mark = [this](EVital V, bool bPending) { if (bPending) ConfirmedRemaining[V] = ConfirmedSeconds; };
	Mark(VTidal, C->IsTidalVolumePending() || bMode);
	Mark(VInsp, C->IsInspPressurePending() || bMode);
	Mark(VPEEP, C->IsPEEPPending());
	Mark(VRate, C->IsRespRatePending());
	for (int32 K = 0; K < static_cast<int32>(EVentSetting::Count); ++K)
	{
		const EVentSetting S = static_cast<EVentSetting>(K);
		const bool bPrimary = S == EVentSetting::TidalVolume || S == EVentSetting::InspPressure || S == EVentSetting::PressureSupport;
		if (C->IsSettingPending(S) || (bMode && bPrimary))
		{
			ItemConfirmedRemaining[K] = ConfirmedSeconds;
		}
	}
	SetEntry(FString());
	C->ConfirmPending(); // fires OnPendingChanged -> refresh
}

void UVentScreenViewModel::Cancel()
{
	if (UVentilatorController* C = Controller.Get())
	{
		SetEntry(FString());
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

void UVentScreenViewModel::ToggleWindow(EVentWindow Window)
{
	SetOpenWindow(GetOpenWindow() == Window ? EVentWindow::None : Window);
	ClearSelection();
	RefreshWindows();
}

void UVentScreenViewModel::SelectItem(int32 ItemId)
{
	const UVentilatorController* C = Controller.Get();
	if (!C || !Items.IsValidIndex(ItemId) || ItemId == SelectedItem || !IsItemAvailable(ItemId, C->GetPendingMode()))
	{
		ClearSelection();
		return;
	}
	if (UVentItemViewModel* Old = GetItem(SelectedItem))
	{
		Old->SetbSelected(false);
	}
	Entry.Reset();
	SetSelectedItem(ItemId);
	Items[ItemId]->SetbSelected(true);
	RefreshSelection();
	OnAdjustTargetChanged.Broadcast();
}

void UVentScreenViewModel::ClearSelection()
{
	if (SelectedItem == VentItem::None)
	{
		return;
	}
	if (UVentItemViewModel* Old = GetItem(SelectedItem))
	{
		Old->SetbSelected(false);
	}
	Entry.Reset();
	SetSelectedItem(VentItem::None);
	RefreshSelection();
	OnAdjustTargetChanged.Broadcast();
}

bool UVentScreenViewModel::GetSelectedValue(float& OutValue, FMedXRDialRange& OutRange) const
{
	const UVentilatorController* C = Controller.Get();
	if (!C || SelectedItem == VentItem::None)
	{
		return false;
	}
	if (VentItem::IsSetting(SelectedItem))
	{
		const EVentSetting S = static_cast<EVentSetting>(SelectedItem);
		OutValue = C->GetPendingSetting(S);
		OutRange = UVentilatorController::GetSettingRange(S);
	}
	else if (VentItem::IsLimit(SelectedItem))
	{
		const EVentAlarmLimit L = static_cast<EVentAlarmLimit>(SelectedItem - VentItem::FirstLimit);
		OutValue = C->GetAlarmLimit(L);
		OutRange = UVentilatorController::GetAlarmLimitRange(L);
	}
	else
	{
		OutValue = HeightCm;
		OutRange = FMedXRDialRange(130.f, 210.f, 1.f);
	}
	return true;
}

void UVentScreenViewModel::SetSelectedValue(float Value)
{
	UVentilatorController* C = Controller.Get();
	float Current;
	FMedXRDialRange R;
	if (!C || !GetSelectedValue(Current, R))
	{
		return;
	}
	const float Step = FMath::Max(R.Step, 0.001f);
	const float Snapped = FMath::Clamp(R.Min + FMath::RoundToFloat((Value - R.Min) / Step) * Step, R.Min, R.Max);
	if (VentItem::IsSetting(SelectedItem))
	{
		C->AdjustSetting(static_cast<EVentSetting>(SelectedItem), Snapped); // OnPendingChanged refreshes
		if (!C->bRequireConfirm)
		{
			Poll(0.f);
		}
		return;
	}
	if (VentItem::IsLimit(SelectedItem))
	{
		C->SetAlarmLimit(static_cast<EVentAlarmLimit>(SelectedItem - VentItem::FirstLimit), Snapped);
	}
	else
	{
		HeightCm = Snapped;
	}
	Poll(0.f);
	OnAdjustTargetChanged.Broadcast();
}

void UVentScreenViewModel::StepSelected(int32 Direction)
{
	float Current;
	FMedXRDialRange R;
	if (GetSelectedValue(Current, R))
	{
		Entry.Reset();
		SetSelectedValue(Current + FMath::Sign(Direction) * R.Step);
		RefreshSelection();
	}
}

void UVentScreenViewModel::SetEntry(const FString& InEntry)
{
	Entry = InEntry;
	RefreshSelection();
}

void UVentScreenViewModel::PressKey(int32 Key)
{
	if (SelectedItem == VentItem::None)
	{
		return;
	}
	FString E = Entry;
	if (Key >= 0 && Key <= 9)
	{
		if (E.Len() < MaxEntryChars)
		{
			E.AppendChar(TEXT('0') + Key);
		}
	}
	else if (Key == VentKey::Dot)
	{
		if (!E.Contains(TEXT(".")) && E.Len() < MaxEntryChars)
		{
			E += E.IsEmpty() ? TEXT("0.") : TEXT(".");
		}
	}
	else if (Key == VentKey::Back)
	{
		E.LeftChopInline(1);
	}
	else if (Key == VentKey::Clear)
	{
		E.Reset();
	}
	else if (Key == VentKey::Enter)
	{
		if (!E.IsEmpty())
		{
			const float Typed = FCString::Atof(*E);
			Entry.Reset();
			SetSelectedValue(Typed);
			RefreshSelection();
			OnAdjustTargetChanged.Broadcast(); // the knob jumps to the typed value
		}
		return;
	}
	SetEntry(E);
}

void UVentScreenViewModel::SelectMode(EVentMode Mode)
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->AdjustVentMode(Mode);
		if (!C->bRequireConfirm)
		{
			Poll(0.f);
		}
	}
}

void UVentScreenViewModel::ToggleO2Enrichment()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->ToggleO2Enrichment();
		Poll(0.f);
	}
}

void UVentScreenViewModel::ManualBreath()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->ManualBreath();
		Poll(0.f);
	}
}

void UVentScreenViewModel::ToggleSigh()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->SetSigh(!C->IsSighOn());
		Poll(0.f);
	}
}

void UVentScreenViewModel::ChoosePatientEffort(int32 Level)
{
	// Rate (b/min) and peak effort (cmH2O): none, weak, normal, distressed.
	static const FVector2f Presets[EffortLevels] = { { 0.f, 0.f }, { 10.f, 2.f }, { 16.f, 5.f }, { 30.f, 10.f } };
	const int32 L = FMath::Clamp(Level, 0, EffortLevels - 1);
	if (UVentilatorController* C = Controller.Get())
	{
		C->SetPatientEffort(Presets[L].X, Presets[L].Y);
	}
	SetPatientEffortLevel(L);
	RefreshWindows();
}

void UVentScreenViewModel::ChooseFemale(bool bInFemale)
{
	SetbFemale(bInFemale);
	Poll(0.f);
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
	for (float& R : ItemConfirmedRemaining)
	{
		R = FMath::Max(0.f, R - DeltaSeconds);
	}
	FVentStatusState VS;
	GetVentStatus(VS);
	InZoneSeconds = VS.bActive && VS.bAllInZone ? InZoneSeconds + DeltaSeconds : 0.f;

	RefreshStatus();
	RefreshAlarm();
	RefreshVitals();
	RefreshG5();
	RefreshItems();
	RefreshSelection();
	RefreshWindows();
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
		? FText::Format(LOCTEXT("ModeChange", "{0} -> {1}"), VentScreenText::ModeShort(C->GetMode()), VentScreenText::ModeShort(C->GetPendingMode()))
		: VentScreenText::ModeShort(C->GetMode());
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

	using namespace VentScreenText;
	const EVentAlarm A = C->GetActiveAlarms();
	const int32 Ppeak = FMath::RoundToInt(C->GetLastPeakPressure());
	const int32 VTe = FMath::RoundToInt(C->GetLastExhaledVt());
	const FText MV = Number(C->GetMeasuredMinuteVolume(), 1);
	const int32 F = FMath::RoundToInt(C->GetMeasuredRate());
	FText AlarmTitle, AlarmBody;
	// One banner: the most urgent condition. Disconnect explains LowPressure/LowVt, so it goes first.
	if (EnumHasAnyFlags(A, EVentAlarm::Disconnect))
	{
		AlarmTitle = LOCTEXT("AlarmDisconnect", "Circuit disconnected");
		AlarmBody = LOCTEXT("AlarmDisconnectBody", "No airway pressure. Check the circuit connection at the ventilator and the patient.");
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::Apnea))
	{
		AlarmTitle = LOCTEXT("AlarmApnea", "Apnea");
		AlarmBody = FText::Format(LOCTEXT("AlarmApneaBody", "No breath for {0} s. Check the patient; give a manual breath or choose a mode with mandatory breaths."),
			FMath::RoundToInt(C->GetTimeSinceLastBreath()));
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::HighPressure))
	{
		AlarmTitle = LOCTEXT("AlarmHighP", "High airway pressure");
		AlarmBody = FText::Format(LOCTEXT("AlarmHighPBody", "Ppeak {0} cmH2O. Check for a kinked tube or secretions, then lung compliance."), Ppeak);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::LowMinuteVolume))
	{
		AlarmTitle = LOCTEXT("AlarmLowMV", "Low minute volume");
		AlarmBody = FText::Format(LOCTEXT("AlarmLowMVBody", "ExpMinVol {0} l/min. Check for a leak or a falling rate, then Vt and Rate."), MV);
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
	else if (EnumHasAnyFlags(A, EVentAlarm::HighMinuteVolume))
	{
		AlarmTitle = LOCTEXT("AlarmHighMV", "High minute volume");
		AlarmBody = FText::Format(LOCTEXT("AlarmHighMVBody", "ExpMinVol {0} l/min. Is the patient breathing fast, or is the trigger too sensitive?"), MV);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::HighTidalVolume))
	{
		AlarmTitle = LOCTEXT("AlarmHighVt", "High tidal volume");
		AlarmBody = FText::Format(LOCTEXT("AlarmHighVtBody", "VTe {0} mL. Compliance may have improved: lower Pcontrol or Psupport."), VTe);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::HighRate))
	{
		AlarmTitle = LOCTEXT("AlarmHighF", "High frequency");
		AlarmBody = FText::Format(LOCTEXT("AlarmHighFBody", "fTotal {0} b/min. The patient may be distressed, in pain or under-supported."), F);
	}
	else if (EnumHasAnyFlags(A, EVentAlarm::LowRate))
	{
		AlarmTitle = LOCTEXT("AlarmLowF", "Low frequency");
		AlarmBody = FText::Format(LOCTEXT("AlarmLowFBody", "fTotal {0} b/min. Check the patient's breathing effort and the Rate."), F);
	}
	else if (C->GetState() == EVentState::Standby)
	{
		AlarmTitle = LOCTEXT("AdvisoryStandby", "Standby: not ventilating");
		AlarmBody = LOCTEXT("AdvisoryStandbyBody", "Confirm the settings, then press Start.");
	}

	if (C->IsSilenced() && A != EVentAlarm::None)
	{
		AlarmBody = FText::Format(LOCTEXT("SilencedFmt", "{0} Silenced for {1}."), AlarmBody, Clock(C->GetSilenceRemaining()));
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
	const bool bStats = bMeasuring && C->HasBreathStats();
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
	const EVentAlarm VolumeCauses = EVentAlarm::LowTidalVolume | EVentAlarm::HighTidalVolume | EVentAlarm::Disconnect;
	const EVentAlarm MinVolCauses = EVentAlarm::LowTidalVolume | EVentAlarm::Disconnect | EVentAlarm::LowMinuteVolume | EVentAlarm::HighMinuteVolume | EVentAlarm::Apnea;
	const EVentAlarm RateCauses = EVentAlarm::HighRate | EVentAlarm::LowRate | EVentAlarm::Apnea;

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

	// fTotal: measured over the last breaths (patient triggers can raise it above the set rate).
	RespRate->SetValue(bStats ? Number(C->GetMeasuredRate()) : Dash());
	RespRate->SetSetpoint(C->IsRespRatePending() ? Set(C->GetPendingRespRate()) : FText::GetEmpty());
	RespRate->SetState(StateFor(VRate, C->IsRespRatePending(), RateCauses, A));

	// ExpMinVol: exhaled volume per minute over the last breaths.
	MinuteVolume->SetValue(bStats ? Number(C->GetMeasuredMinuteVolume(), 1) : Dash());
	MinuteVolume->SetState(StateFor(VMinute, false, MinVolCauses, A));

	// Pinsp: setting in pressure control; not used in volume control.
	const bool bPinspPending = C->IsInspPressurePending() || bMode;
	InspPressure->SetValue(C->IsPressureControl() ? Number(Applied.InspPressure_cmH2O) : Dash());
	InspPressure->SetSetpoint(bPCNext && (bPinspPending || !C->IsPressureControl()) ? Set(C->GetPendingInspPressure()) : FText::GetEmpty());
	InspPressure->SetState(StateFor(VInsp, bPinspPending, EVentAlarm::None, A));
}

// ---------------------------------------------------------------------------------------------------------------------
// G5-style screen: mode box and the extra monitored parameters.

void UVentScreenViewModel::RefreshG5()
{
	using namespace VentScreenText;
	const UVentilatorController* C = Controller.Get();
	const TArray<UMedXRVitalViewModel*> Extra = { IERatio, MeanPressure, AutoPEEP, StaticCompliance, InspResistance, Oxygen,
		SpontRate, SpontMinuteVolume, ExpTimeConstant, RapidShallow, VtPerKg };
	for (UMedXRVitalViewModel* V : Extra)
	{
		V->SetState(EMedXRVitalState::Normal); // derived values never alarm themselves: the alarm highlights Ppeak, ExpMinVol, VTE and fTotal
	}
	if (!C)
	{
		for (UMedXRVitalViewModel* V : Extra)
		{
			V->SetValue(Dash());
		}
		SetModeName(ModeDisplayName(EVentMode::VolumeControl));
		SetbModePending(false);
		SetbVentilating(false);
		return;
	}

	const FVentSettings& Applied = C->GetSettings();
	const FLungParams& Lung = C->GetLungParams();
	const EVentState St = C->GetState();
	const bool bMeasuring = St == EVentState::Ventilating || St == EVentState::Alarm;
	const bool bStats = bMeasuring && C->HasBreathStats();
	const bool bConnected = C->IsCircuitConnected();

	SetModeName(ModeDisplayName(C->GetPendingMode()));
	SetbModePending(C->IsModePending());
	SetbVentilating(bMeasuring);
	SetActiveMode(static_cast<int32>(C->GetMode()));
	SetPendingMode(static_cast<int32>(C->GetPendingMode()));

	// I:E from the timing settings (mandatory breaths).
	if (VentMode::HasMandatory(Applied.Mode))
	{
		const float Ti = Applied.EffectiveInspTime_s();
		const float Te = FMath::Max(Applied.Period_s() - Ti, 0.01f);
		IERatio->SetValue(FText::Format(LOCTEXT("IEFmt", "1:{0}"), Number(Te / FMath::Max(Ti, 0.01f), 1)));
	}
	else
	{
		IERatio->SetValue(Dash());
	}

	// Pmean and AutoPEEP over the last breath in the buffer.
	float SumPaw = 0.f, MinVol = TNumericLimits<float>::Max();
	int32 N = 0;
	const float Since = C->GetLatestSample().T - Applied.Period_s();
	C->ForEachSample([&](const FVentSample& S)
	{
		if (S.T >= Since)
		{
			SumPaw += S.Paw_cmH2O;
			MinVol = FMath::Min(MinVol, S.Volume_mL);
			++N;
		}
	});
	const bool bLungData = bMeasuring && bConnected && N > 0;
	const float Cmp = FMath::Max(Lung.Compliance_mL_per_cmH2O, 1.f);
	MeanPressure->SetValue(bMeasuring && N > 0 ? Number(SumPaw / N) : Dash());
	AutoPEEP->SetValue(bLungData ? Number(FMath::Max(0.f, MinVol) / Cmp, 1) : Dash());
	// The G5 derives Cstat and Rinsp breath by breath (least-squares fit); the model's lung is what that fit recovers.
	StaticCompliance->SetValue(bLungData ? Number(Lung.Compliance_mL_per_cmH2O) : Dash());
	InspResistance->SetValue(bLungData ? Number(Lung.Resistance_cmH2O_per_L_s) : Dash());
	ExpTimeConstant->SetValue(bLungData ? Number(Lung.TimeConstant_s(), 2) : Dash());

	Oxygen->SetValue(St != EVentState::Off ? Number(C->GetMeasuredOxygen()) : Dash());
	SpontRate->SetValue(bStats ? Number(C->GetMeasuredSpontRate()) : Dash());
	SpontMinuteVolume->SetValue(bStats ? Number(C->GetMeasuredSpontMinuteVolume(), 1) : Dash());
	const float VtL = C->GetLastExhaledVt() * 0.001f;
	RapidShallow->SetValue(bStats && VtL > 0.01f ? Number(C->GetMeasuredRate() / VtL) : Dash());
	VtPerKg->SetValue(bMeasuring ? Number(C->GetLastExhaledVt() / GetIdealBodyWeightKg(), 1) : Dash());
}

// ---------------------------------------------------------------------------------------------------------------------
// Touchable items: settings show what will be applied (amber while pending, then the "confirmed" fade).

bool UVentScreenViewModel::IsItemAvailable(int32 ItemId, EVentMode M) const
{
	if (!VentItem::IsSetting(ItemId))
	{
		return true;
	}
	switch (static_cast<EVentSetting>(ItemId))
	{
	case EVentSetting::TidalVolume:     return VentMode::IsVolume(M);
	case EVentSetting::InspPressure:    return VentMode::IsPressure(M);
	case EVentSetting::PressureSupport:
	case EVentSetting::ETS:             return VentMode::HasSupport(M);
	case EVentSetting::RespRate:
	case EVentSetting::InspTime:        return VentMode::HasMandatory(M);
	default:                            return true;
	}
}

void UVentScreenViewModel::RefreshItems()
{
	using namespace VentScreenText;
	const UVentilatorController* C = Controller.Get();
	const EVentMode M = C ? C->GetPendingMode() : EVentMode::VolumeControl;
	const bool bMode = C && C->IsModePending();
	for (int32 K = 0; K < Items.Num(); ++K)
	{
		UVentItemViewModel* I = Items[K];
		const FVentItemInfo Info = Item(K);
		I->SetbAvailable(IsItemAvailable(K, M));
		if (!C)
		{
			I->SetValue(Dash());
			I->SetState(EMedXRVitalState::Normal);
			continue;
		}
		EMedXRVitalState State = EMedXRVitalState::Normal;
		float Value;
		if (VentItem::IsSetting(K))
		{
			const EVentSetting S = static_cast<EVentSetting>(K);
			Value = C->GetPendingSetting(S);
			const bool bPrimary = S == EVentSetting::TidalVolume || S == EVentSetting::InspPressure || S == EVentSetting::PressureSupport;
			if (C->IsSettingPending(S) || (bMode && bPrimary && I->GetbAvailable()))
			{
				State = EMedXRVitalState::Changed;
			}
			else if (ItemConfirmedRemaining[K] > 0.f)
			{
				State = EMedXRVitalState::Confirmed;
			}
		}
		else if (VentItem::IsLimit(K))
		{
			Value = C->GetAlarmLimit(static_cast<EVentAlarmLimit>(K - VentItem::FirstLimit));
		}
		else
		{
			Value = HeightCm;
		}
		I->SetValue(Number(Value, Info.Decimals));
		I->SetState(State);
	}

	// A selected setting that no longer applies (the mode changed) is dropped.
	if (SelectedItem != VentItem::None && !IsItemAvailable(SelectedItem, M))
	{
		ClearSelection();
	}
}

void UVentScreenViewModel::RefreshSelection()
{
	using namespace VentScreenText;
	float Value;
	FMedXRDialRange R;
	if (!GetSelectedValue(Value, R))
	{
		SetSelLabel(FText::GetEmpty());
		SetSelValue(FText::GetEmpty());
		SetSelUnit(FText::GetEmpty());
		SetSelRange(FText::GetEmpty());
		SetSelHint(FText::GetEmpty());
		SetbSelPending(false);
		SetbEntering(false);
		return;
	}
	const FVentItemInfo Info = Item(SelectedItem);
	const int32 RangeDecimals = R.Step < 0.99f ? 1 : 0;
	const bool bSetting = VentItem::IsSetting(SelectedItem);
	const UVentilatorController* C = Controller.Get();
	SetSelLabel(Info.FullName);
	SetSelUnit(Info.Unit);
	SetbEntering(!Entry.IsEmpty());
	SetSelValue(Entry.IsEmpty() ? Number(Value, Info.Decimals) : FText::FromString(Entry + TEXT("_")));
	SetSelRange(FText::Format(LOCTEXT("RangeFmt", "{0} to {1}, step {2}"), Number(R.Min, RangeDecimals), Number(R.Max, RangeDecimals), Number(R.Step, RangeDecimals)));
	SetbSelPending(bSetting && C && C->IsSettingPending(static_cast<EVentSetting>(SelectedItem)));
	SetSelHint(bSetting
		? LOCTEXT("HintSetting", "Turn the knob, use - / +, or type a value and press Enter. Then press Confirm.")
		: LOCTEXT("HintLimit", "Turn the knob, use - / +, or type a value and press Enter. Applies at once."));
}

void UVentScreenViewModel::RefreshWindows()
{
	using namespace VentScreenText;
	const UVentilatorController* C = Controller.Get();

	// Modes.
	const EVentMode Next = C ? C->GetPendingMode() : EVentMode::VolumeControl;
	FText Info = ModeDescription(Next);
	if (C && C->IsModePending())
	{
		Info = FText::Format(LOCTEXT("ModePendingFmt", "{0}\n\nPress Confirm to change from {1} to {2}, or Cancel."), Info, ModeDisplayName(C->GetMode()), ModeDisplayName(Next));
	}
	SetModeInfo(Info);

	// Events: newest first. Rebuilt only when the log changes.
	if (!C)
	{
		SetEventsText(LOCTEXT("NoEvents", "No events."));
		EventsRevision = INDEX_NONE;
	}
	else if (C->GetEventLogRevision() != EventsRevision)
	{
		EventsRevision = C->GetEventLogRevision();
		const TArray<FVentEventEntry>& Log = C->GetEventLog();
		FString Lines;
		constexpr int32 MaxLines = 15;
		for (int32 K = Log.Num() - 1, Shown = 0; K >= 0 && Shown < MaxLines; --K, ++Shown)
		{
			Lines += FString::Printf(TEXT("%s   %s%s\n"), *ClockHMS(Log[K].Time), Log[K].Priority >= EVentAlarmPriority::Medium ? TEXT("! ") : TEXT(""), *Log[K].Text.ToString());
		}
		SetEventsText(Lines.IsEmpty() ? LOCTEXT("NoEventsYet", "No events yet.") : FText::FromString(Lines));
	}

	// Tools, Additions and Patient.
	SetbSighOn(C && C->IsSighOn());
	SetbO2Enrichment(C && C->IsO2Enrichment());
	FString Tools;
	if (!C || C->GetState() == EVentState::Off)
	{
		Tools = TEXT("Power on to use the tools.");
	}
	else
	{
		Tools = C->IsO2Enrichment()
			? FString::Printf(TEXT("O2 enrichment: 100%% for %s more, then back to %.0f%%."), *Clock(C->GetO2EnrichRemaining()).ToString(), C->GetSettings().Oxygen_pct)
			: FString::Printf(TEXT("O2 enrichment: off. Oxygen %.0f%%. Press for 100%% for 2 minutes (before suctioning)."), C->GetSettings().Oxygen_pct);
		Tools += C->GetState() == EVentState::Standby
			? TEXT("\nManual breath: start ventilation first.")
			: TEXT("\nManual breath: one mandatory breath at the end of this expiration.");
	}
	SetToolsText(FText::FromString(Tools));

	const float Ibw = GetIdealBodyWeightKg();
	FString Patient = FString::Printf(TEXT("Ideal body weight (IBW): %.0f kg"), Ibw);
	if (C)
	{
		const float Vt = C->GetPendingTidalVolume();
		Patient += FString::Printf(TEXT("\nVt setting %.0f ml = %.1f ml/kg IBW (lung-protective: 6-8 ml/kg, %.0f-%.0f ml)"), Vt, Vt / Ibw, 6.f * Ibw, 8.f * Ibw);
	}
	SetPatientInfo(FText::FromString(Patient));

	// System.
	FString Sys = TEXT("Ventilator: G5-style training simulator (MedXR). Not a medical device.\nPower: mains, battery 100%\nOxygen supply: wall, 4.0 bar");
	if (C)
	{
		const FLungParams& L = C->GetLungParams();
		Sys += FString::Printf(TEXT("\nOperating time since power-on: %s\nLung model: single compartment, C %.0f ml/cmH2O, R %.0f cmH2O/l/s, RCexp %.2f s"),
			*ClockHMS(C->GetOperatingTime()), L.Compliance_mL_per_cmH2O, L.Resistance_cmH2O_per_L_s, L.TimeConstant_s());
		Sys += L.SpontRate_bpm > 0.f && L.Effort_cmH2O > 0.f
			? FString::Printf(TEXT("\nPatient breathing: %.0f b/min, effort %.0f cmH2O"), L.SpontRate_bpm, L.Effort_cmH2O)
			: FString(TEXT("\nPatient breathing: none (sedated)"));
	}
	SetSystemText(FText::FromString(Sys));
}

// ---------------------------------------------------------------------------------------------------------------------
// Live panels: Dynamic Lung, Vent Status, loops

void UVentScreenViewModel::GetDynamicLung(FVentDynamicLungState& Out) const
{
	Out = FVentDynamicLungState();
	const UVentilatorController* C = Controller.Get();
	if (!C || C->GetState() == EVentState::Off)
	{
		return;
	}
	const FLungParams& Lung = C->GetLungParams();
	Out.bActive = true;
	Out.bVentilating = C->GetState() == EVentState::Ventilating || C->GetState() == EVentState::Alarm;
	Out.bDisconnected = !C->IsCircuitConnected();
	Out.bSpontaneous = Out.bVentilating && C->GetLatestSample().bSpontaneous;
	Out.VolumeFraction = Out.bVentilating ? FMath::Max(0.f, C->GetLatestSample().Volume_mL) / 500.f : 0.f;
	Out.ComplianceFactor = Lung.Compliance_mL_per_cmH2O / 50.f;
	Out.ResistanceFactor = Lung.Resistance_cmH2O_per_L_s / 10.f;
}

void UVentScreenViewModel::GetVentStatus(FVentStatusState& Out) const
{
	using namespace VentScreenText;
	Out = FVentStatusState();
	Out.Groups[0] = LOCTEXT("VSOxygenation", "Oxygenation");
	Out.Groups[1] = LOCTEXT("VSCO2", "CO2 elimination");
	Out.Groups[2] = LOCTEXT("VSActivity", "Patient activity");

	const UVentilatorController* C = Controller.Get();
	const bool bMeasuring = C && (C->GetState() == EVentState::Ventilating || C->GetState() == EVentState::Alarm);
	const bool bStats = bMeasuring && C->HasBreathStats();
	Out.bActive = bStats;

	// Scale (min..max), weaning zone (low..high) and value of each column. Training values, G5-style; not clinical advice.
	struct FDef { FText Label; FText Unit; float Min, Max, ZoneLow, ZoneHigh; float Value; bool bValid; int32 Decimals; };
	const float F = bStats ? C->GetMeasuredRate() : 0.f;
	const float VtL = bStats ? C->GetLastExhaledVt() * 0.001f : 0.f;
	const float Pinsp = bStats ? FMath::Max(0.f, C->GetLastPeakPressure() - C->GetSettings().PEEP_cmH2O) : 0.f;
	const float SpontPct = bStats && F > 0.f ? 100.f * C->GetMeasuredSpontRate() / F : 0.f;
	const FDef Defs[FVentStatusState::Count] = {
		{ LOCTEXT("VSOxygen", "Oxygen"), LOCTEXT("pct", "%"), 21.f, 100.f, 21.f, 40.f, C ? C->GetMeasuredOxygen() : 21.f, C && C->GetState() != EVentState::Off, 0 },
		{ LOCTEXT("VSPEEP", "PEEP"), LOCTEXT("cmH2O", "cmH2O"), 0.f, 20.f, 0.f, 8.f, C ? C->GetSettings().PEEP_cmH2O : 0.f, C && C->GetState() != EVentState::Off, 0 },
		{ LOCTEXT("VSMinVol", "MinVol"), LOCTEXT("lmin", "l/min"), 0.f, 20.f, 4.f, 12.f, bStats ? C->GetMeasuredMinuteVolume() : 0.f, bStats, 1 },
		{ LOCTEXT("VSPinsp", "Pinsp"), LOCTEXT("cmH2O", "cmH2O"), 0.f, 40.f, 0.f, 10.f, Pinsp, bStats, 0 },
		{ LOCTEXT("VSRSB", "RSB"), LOCTEXT("bminl", "1/(l*min)"), 0.f, 200.f, 0.f, 105.f, VtL > 0.01f ? F / VtL : 0.f, bStats && VtL > 0.01f, 0 },
		{ LOCTEXT("VSfSpont", "fSpont"), LOCTEXT("pctTotal", "% fTotal"), 0.f, 100.f, 75.f, 100.f, SpontPct, bStats, 0 },
	};
	bool bAll = true;
	for (int32 K = 0; K < FVentStatusState::Count; ++K)
	{
		const FDef& D = Defs[K];
		FVentStatusIndicator& I = Out.Indicators[K];
		const float Span = FMath::Max(D.Max - D.Min, KINDA_SMALL_NUMBER);
		I.Label = D.Label;
		I.Unit = D.Unit;
		I.bValid = D.bValid;
		I.Value = D.bValid ? Number(D.Value, D.Decimals) : Dash();
		I.Fraction = FMath::Clamp((D.Value - D.Min) / Span, 0.f, 1.f);
		I.ZoneLow = (D.ZoneLow - D.Min) / Span;
		I.ZoneHigh = (D.ZoneHigh - D.Min) / Span;
		I.bInZone = D.bValid && D.Value >= D.ZoneLow && D.Value <= D.ZoneHigh;
		bAll &= I.bInZone;
	}
	Out.bAllInZone = bStats && bAll;
	Out.InZoneSeconds = Out.bAllInZone ? InZoneSeconds : 0.f;
}

bool UVentScreenViewModel::GetLoopData(bool bPressureVolume, TArray<FVector2f>& OutCurrent, TArray<FVector2f>& OutPrevious, FVector2f& OutMin, FVector2f& OutMax) const
{
	OutCurrent.Reset();
	OutPrevious.Reset();
	const UVentilatorController* C = Controller.Get();
	float MaxP = 0.f, MaxV = 0.f, MaxF = 0.f;
	if (C)
	{
		// Split the buffer into breaths; keep the one in progress and the one before it.
		C->ForEachSample([&](const FVentSample& S)
		{
			if (S.bBreathStart)
			{
				OutPrevious = MoveTemp(OutCurrent);
				OutCurrent.Reset();
			}
			const FVector2f P = bPressureVolume ? FVector2f(S.Paw_cmH2O, S.Volume_mL) : FVector2f(S.Volume_mL, S.Flow_L_s * 60.f);
			OutCurrent.Add(P);
			MaxP = FMath::Max(MaxP, S.Paw_cmH2O);
			MaxV = FMath::Max(MaxV, S.Volume_mL);
			MaxF = FMath::Max(MaxF, FMath::Abs(S.Flow_L_s * 60.f));
		});
	}
	const float VolMax = FMath::Max(600.f, FMath::CeilToFloat((MaxV + 50.f) / 200.f) * 200.f);
	if (bPressureVolume)
	{
		OutMin = FVector2f(0.f, 0.f);
		OutMax = FVector2f(FMath::Max(40.f, FMath::CeilToFloat((MaxP + 5.f) / 10.f) * 10.f), VolMax);
	}
	else
	{
		const float FlowMax = FMath::Max(60.f, FMath::CeilToFloat((MaxF + 5.f) / 20.f) * 20.f);
		OutMin = FVector2f(0.f, -FlowMax);
		OutMax = FVector2f(VolMax, FlowMax);
	}
	return OutCurrent.Num() > 1;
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
	const bool bVolume = Channel == EMedXRWaveChannel::Volume;

	// Newest sample on the right edge; the trace scrolls left.
	float Peak = 0.f;
	C->ForEachSample([&](const FVentSample& S)
	{
		const float Y = bPressure ? S.Paw_cmH2O : (bVolume ? S.Volume_mL : S.Flow_L_s * 60.f);
		Out.Points.Emplace(1.f - (Newest - S.T) / Window, Y);
		Peak = FMath::Max(Peak, FMath::Abs(Y));
	});

	if (bPressure)
	{
		Out.MinValue = 0.f;
		Out.MaxValue = FMath::Max(40.f, FMath::CeilToFloat((Peak + 5.f) / 10.f) * 10.f);
		Out.Baseline = C->GetSettings().PEEP_cmH2O;
	}
	else if (bVolume)
	{
		Out.MinValue = 0.f;
		Out.MaxValue = FMath::Max(600.f, FMath::CeilToFloat((Peak + 50.f) / 200.f) * 200.f);
		Out.Baseline = 0.f;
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
