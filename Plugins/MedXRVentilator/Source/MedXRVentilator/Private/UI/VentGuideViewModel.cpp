#include "UI/VentGuideViewModel.h"

#include "Training/MedXRTrainingSubsystem.h"

#define LOCTEXT_NAMESPACE "VentGuide"

UVentGuideViewModel::UVentGuideViewModel()
{
	Snap = nullptr; // the ventilator has no snap feedback

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		Step->OnPrimary.AddUObject(this, &UVentGuideViewModel::HandlePrimary);
		Step->OnSecondary.AddUObject(this, &UVentGuideViewModel::HandleSecondary);
	}
	Step->SetModuleName(LOCTEXT("Module", "Ventilator"));
	Step->SetTotal(StepCount);
}

void UVentGuideViewModel::InitializeViewModel(UObject* Context)
{
	Super::InitializeViewModel(Context);
	if (const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(Context))
	{
		TrainingMode = Training->GetMode();
	}
	ApplyCard();
}

void UVentGuideViewModel::DeinitializeViewModel()
{
	Unbind();
	StopTicker();
	Super::DeinitializeViewModel();
}

void UVentGuideViewModel::BeginDestroy()
{
	StopTicker();
	Super::BeginDestroy();
}

void UVentGuideViewModel::SetTrainingMode(EMedXRTrainingMode InMode)
{
	TrainingMode = InMode;
	ApplyCard();
}

void UVentGuideViewModel::SetHasScenario(bool bInHasScenario)
{
	bHasScenario = bInHasScenario;
	ApplyCard();
}

void UVentGuideViewModel::SetController(UVentilatorController* InController)
{
	Unbind();
	Controller = InController;

	Current = 0;
	bModeChosen = bHintShown = bScenarioStarted = bScenarioDone = false;
	Responded = Expected = 0;
	StartTime = FPlatformTime::Seconds();
	FinishTime = 0.0;

	if (InController)
	{
		InitialMode = static_cast<int32>(InController->GetMode());
		InController->OnStateChanged.AddDynamic(this, &UVentGuideViewModel::HandleStateChanged);
		InController->OnPendingChanged.AddDynamic(this, &UVentGuideViewModel::HandlePendingChanged);
		InController->OnScenarioFinished.AddDynamic(this, &UVentGuideViewModel::HandleScenarioFinished);
		if (!TickerHandle.IsValid())
		{
			// Catches settings applied without a confirm step (bRequireConfirm off) and anything else event-less.
			TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
			{
				Poll();
				return true;
			}), 0.25f);
		}
	}
	else
	{
		StopTicker();
	}
	ApplyCard();
	Poll();
}

void UVentGuideViewModel::Unbind()
{
	if (UVentilatorController* C = Controller.Get())
	{
		C->OnStateChanged.RemoveDynamic(this, &UVentGuideViewModel::HandleStateChanged);
		C->OnPendingChanged.RemoveDynamic(this, &UVentGuideViewModel::HandlePendingChanged);
		C->OnScenarioFinished.RemoveDynamic(this, &UVentGuideViewModel::HandleScenarioFinished);
	}
	Controller = nullptr;
}

void UVentGuideViewModel::StopTicker()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
}

void UVentGuideViewModel::HandleStateChanged(EVentState, EVentState) { Poll(); }
void UVentGuideViewModel::HandlePendingChanged()                     { Poll(); }

void UVentGuideViewModel::HandleScenarioFinished(int32 InResponded, int32 InExpected)
{
	Responded = InResponded;
	Expected = InExpected;
	bScenarioDone = true;
	Poll();
}

void UVentGuideViewModel::HandlePrimary()
{
	if (Current == 1)
	{
		bModeChosen = true; // "Keep this mode"
		Poll();
	}
	else if (Current == 5 && bHasScenario && !bScenarioStarted)
	{
		bScenarioStarted = true;
		OnRunScenario.Broadcast();
		ApplyCard();
	}
}

void UVentGuideViewModel::HandleSecondary()
{
	if (TrainingMode == EMedXRTrainingMode::Practice && !bHintShown)
	{
		bHintShown = true;
		ApplyCard();
	}
}

bool UVentGuideViewModel::IsStepDone(int32 Index) const
{
	const UVentilatorController* C = Controller.Get();
	if (!C)
	{
		return false;
	}
	const FVentSettings& S = C->GetSettings();
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 0.5f); };
	switch (Index)
	{
	case 0: return C->GetState() != EVentState::Off;
	case 1: return bModeChosen || static_cast<int32>(C->GetMode()) != InitialMode;
	case 2: return C->GetMode() == EVentMode::SPONT ? true
		: C->IsPressureControl() ? Near(S.InspPressure_cmH2O, TargetInspPressure) : Near(S.TidalVolume_mL, TargetTidalVolume);
	case 3: return Near(S.RespRate_bpm, TargetRespRate) && Near(S.PEEP_cmH2O, TargetPEEP);
	case 4: return C->GetState() == EVentState::Ventilating || C->GetState() == EVentState::Alarm;
	case 5: return bScenarioDone;
	default: return false;
	}
}

void UVentGuideViewModel::Poll()
{
	bool bAdvanced = false;
	while (!IsFinished() && IsStepDone(Current))
	{
		Advance();
		bAdvanced = true;
	}
	if (!bAdvanced)
	{
		ApplyCard(); // e.g. VC/PC flipped, which rewrites step 3
	}
}

void UVentGuideViewModel::Advance()
{
	++Current;
	bHintShown = false;
	UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get());
	if (Training)
	{
		Training->RecordStepsDone(Current);
	}
	if (IsFinished())
	{
		FinishTime = FPlatformTime::Seconds();
		if (Training)
		{
			Training->RecordCompleted();
		}
	}
	ApplyCard();
}

void UVentGuideViewModel::ApplyCard()
{
	const bool bPC = Controller.IsValid() ? Controller->GetPendingPressureControl() : false;

	FText Title, Body, Primary;
	bool bPrimaryEnabled = true;
	switch (Current)
	{
	case 0:
		Title = LOCTEXT("S1Title", "Power on");
		Body = LOCTEXT("S1Body", "Press POWER on the front panel. The screen shows STANDBY.");
		break;
	case 1:
		Title = LOCTEXT("S2Title", "Choose the mode");
		Body = LOCTEXT("S2Body", "Touch Modes at the top of the screen and pick one: (S)CMV and SIMV control volume, P-CMV and P-SIMV control pressure, SPONT only supports the patient's own breaths. The mode box at the top right shows the choice in amber until you press Confirm. (S)CMV suits this sedated patient.");
		Primary = LOCTEXT("S2Primary", "Keep this mode");
		break;
	case 2:
		Title = bPC ? LOCTEXT("S3TitlePC", "Set Pcontrol to 18 cmH2O") : LOCTEXT("S3TitleVC", "Set VT to 420 mL");
		Body = bPC
			? LOCTEXT("S3BodyPC", "Touch the Pcontrol button on the right of the screen, then turn the knob or type 18 on the keypad and press Enter. The button turns amber until you press Confirm.")
			: LOCTEXT("S3BodyVC", "Touch the Vt button on the right of the screen, then turn the knob or type 420 on the keypad and press Enter (about 7 ml/kg for this patient). The button turns amber until you press Confirm.");
		break;
	case 3:
		Title = LOCTEXT("S4Title", "Set RR 16 and PEEP 8");
		Body = LOCTEXT("S4Body", "Touch Rate and set 16 b/min, then touch PEEP and set 8 cmH2O (knob, - / + or keypad), then press Confirm. Oxygen and the other settings are in the Controls window.");
		break;
	case 4:
		Title = LOCTEXT("S5Title", "Start ventilation");
		Body = LOCTEXT("S5Body", "Press START/STOP. Paw rises to a peak on each breath, flow swings above and below zero, and the Dynamic Lung fills and empties.");
		break;
	case 5:
		Title = LOCTEXT("S6Title", "Run the scenario");
		if (!bScenarioStarted)
		{
			Body = LOCTEXT("S6Body", "Press Run scenario. When an alarm appears, read the alarm bar at the top of the screen, find the cause and fix it.");
			Primary = LOCTEXT("S6Primary", "Run scenario");
			bPrimaryEnabled = bHasScenario;
		}
		else
		{
			Body = LOCTEXT("S6BodyRunning", "Watch the screen. When an alarm appears, read the alarm bar at the top, find the cause and fix it.");
		}
		break;
	default:
	{
		Title = LOCTEXT("DoneTitle", "Module complete");
		const int32 Secs = FMath::RoundToInt(FinishTime - StartTime);
		const FText Time = FText::FromString(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60));
		Body = Expected > 0
			? FText::Format(LOCTEXT("DoneBodyScored", "Alarms answered in time: {0} of {1}. Time: {2}."), Responded, Expected, Time)
			: FText::Format(LOCTEXT("DoneBody", "All six steps done. Time: {0}."), Time);
		break;
	}
	}

	const bool bFinished = IsFinished();
	const bool bHideBody = !bFinished && TrainingMode == EMedXRTrainingMode::Practice && !bHintShown;

	Step->SetStep(FMath::Clamp(Current + 1, 1, StepCount));
	Step->SetTitle(Title);
	Step->SetBody(bHideBody ? FText::GetEmpty() : Body);
	Step->SetPrimaryLabel(Primary);
	Step->SetbPrimaryEnabled(bPrimaryEnabled);
	Step->SetSecondaryLabel(bHideBody ? LOCTEXT("Hint", "Hint") : FText::GetEmpty());
	Step->SetbShowProgress(!bFinished);
	SetbVisible(TrainingMode != EMedXRTrainingMode::Assess || bFinished);
}

#undef LOCTEXT_NAMESPACE
