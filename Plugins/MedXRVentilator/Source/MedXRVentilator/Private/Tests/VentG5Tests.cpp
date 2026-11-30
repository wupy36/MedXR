#include "Misc/AutomationTest.h"
#include "Sim/LungModel.h"
#include "Sim/VentAlarms.h"
#include "UI/VentScreenViewModel.h"
#include "UObject/Package.h"
#include "VentilatorController.h"

#if WITH_DEV_AUTOMATION_TESTS

// G5 steps 2 and 3: spontaneous breathing modes, the new alarms and tools, and the screen's touch / knob / keypad flow.
namespace VentG5Tests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr float Dt = 0.01f;

	struct FBreathCount
	{
		int32 Total = 0;
		int32 Spont = 0;
		int32 Triggered = 0;
	};

	FBreathCount RunModel(FLungModel& M, float Seconds, float& Now)
	{
		FBreathCount N;
		for (int32 i = 0; i < FMath::CeilToInt(Seconds / Dt); ++i)
		{
			const FVentSample S = M.Step(Dt, Now);
			Now += Dt;
			if (S.bBreathStart)
			{
				++N.Total;
				N.Spont += S.bSpontaneous ? 1 : 0;
				N.Triggered += S.bTriggered ? 1 : 0;
			}
		}
		return N;
	}

	void Run(UVentilatorController* C, float Seconds)
	{
		const float FrameDt = 1.f / 72.f;
		for (int32 i = 0; i < FMath::CeilToInt(Seconds / FrameDt); ++i)
		{
			C->AdvanceSimulation(FrameDt);
		}
	}

	void StartVentilating(UVentilatorController* C)
	{
		C->TogglePower();
		C->ToggleVentilation();
	}
}

// SPONT: no breaths at all without effort; with effort every breath is patient-triggered and pressure-supported.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentSpontTriggerTest, "MedXR.Ventilator.G5.SpontBreathsFollowEffort", VentG5Tests::Flags)
bool FVentSpontTriggerTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	FLungModel M;
	M.Set.Mode = EVentMode::SPONT;
	float Now = 0.f;
	const FBreathCount None = RunModel(M, 20.f, Now);
	TestEqual(TEXT("no effort: no breaths"), None.Total, 0);

	M.Lung.SpontRate_bpm = 20.f;
	M.Lung.Effort_cmH2O = 6.f;
	const FBreathCount N = RunModel(M, 30.f, Now);
	TestTrue(*FString::Printf(TEXT("about 10 breaths in 30 s at 20 b/min (got %d)"), N.Total), N.Total >= 8 && N.Total <= 11);
	TestEqual(TEXT("all spontaneous"), N.Spont, N.Total);
	TestEqual(TEXT("all triggered"), N.Triggered, N.Total);
	return true;
}

// (S)CMV: a breathing patient faster than the set rate triggers mandatory breaths (assist), so the rate follows the patient.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentAssistTest, "MedXR.Ventilator.G5.CMVAssistsPatientEffort", VentG5Tests::Flags)
bool FVentAssistTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	FLungModel M;
	M.Set.Mode = EVentMode::VolumeControl;
	M.Set.RespRate_bpm = 10.f;
	float Now = 0.f;
	const FBreathCount Passive = RunModel(M, 30.f, Now);
	TestTrue(*FString::Printf(TEXT("passive: set rate (got %d in 30 s)"), Passive.Total), Passive.Total >= 5 && Passive.Total <= 6);
	TestEqual(TEXT("passive: none spontaneous"), Passive.Spont, 0);

	M.Lung.SpontRate_bpm = 20.f;
	M.Lung.Effort_cmH2O = 6.f;
	const FBreathCount Active = RunModel(M, 30.f, Now);
	TestTrue(*FString::Printf(TEXT("active: faster than set (got %d in 30 s)"), Active.Total), Active.Total >= 8);
	TestEqual(TEXT("CMV breaths are never spontaneous"), Active.Spont, 0);
	TestTrue(TEXT("some triggered"), Active.Triggered > 0);
	return true;
}

// SIMV: mandatory breaths at the set rate, extra efforts between them get pressure support.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentSIMVTest, "MedXR.Ventilator.G5.SIMVMixesMandatoryAndSpontaneous", VentG5Tests::Flags)
bool FVentSIMVTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	FLungModel M;
	M.Set.Mode = EVentMode::SIMV;
	M.Set.RespRate_bpm = 8.f;
	M.Lung.SpontRate_bpm = 24.f;
	M.Lung.Effort_cmH2O = 6.f;
	float Now = 0.f;
	RunModel(M, 10.f, Now);
	const FBreathCount N = RunModel(M, 60.f, Now);
	const int32 Mandatory = N.Total - N.Spont;
	TestTrue(*FString::Printf(TEXT("mandatory near the set rate (got %d in 60 s)"), Mandatory), Mandatory >= 7 && Mandatory <= 11);
	TestTrue(*FString::Printf(TEXT("spontaneous breaths between (got %d)"), N.Spont), N.Spont >= 8);
	return true;
}

// SPONT with a sedated patient: the Apnea alarm comes up after the apnea time and clears once the patient breathes.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentApneaTest, "MedXR.Ventilator.G5.ApneaAlarmInSpont", VentG5Tests::Flags)
bool FVentApneaTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	C->SetVentMode(EVentMode::SPONT);
	C->SetAlarmLimit(EVentAlarmLimit::ApneaTime, 15.f);
	StartVentilating(C);
	Run(C, 10.f);
	TestFalse(TEXT("no apnea yet"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::Apnea));
	Run(C, 8.f);
	TestTrue(TEXT("apnea after 15 s"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::Apnea));
	TestEqual(TEXT("apnea is high priority"), (int32)UVentilatorController::GetAlarmPriority(C->GetActiveAlarms()), (int32)EVentAlarmPriority::High);

	C->SetPatientEffort(16.f, 6.f);
	Run(C, 10.f);
	TestFalse(TEXT("apnea cleared by breathing"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::Apnea));
	TestTrue(*FString::Printf(TEXT("fSpont measured (%.1f)"), C->GetMeasuredSpontRate()), C->GetMeasuredSpontRate() > 10.f);
	return true;
}

// Alarm limits apply at once: a high-Vt limit below the delivered volume raises High Vt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentLimitTest, "MedXR.Ventilator.G5.AlarmLimitApplies", VentG5Tests::Flags)
bool FVentLimitTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	StartVentilating(C);
	Run(C, 15.f);
	TestFalse(TEXT("no high Vt with defaults"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::HighTidalVolume));
	C->SetAlarmLimit(EVentAlarmLimit::VtHigh, C->GetSettings().TidalVolume_mL - 100.f);
	Run(C, 10.f);
	TestTrue(TEXT("high Vt after lowering the limit"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::HighTidalVolume));
	return true;
}

// Oxygen: the measured value follows the setting with a lag; O2 enrichment drives it to 100 % and then times out.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentOxygenTest, "MedXR.Ventilator.G5.OxygenAndEnrichment", VentG5Tests::Flags)
bool FVentOxygenTest::RunTest(const FString&)
{
	using namespace VentG5Tests;
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	C->bRequireConfirm = false;
	StartVentilating(C);
	C->AdjustSetting(EVentSetting::Oxygen, 40.f);
	Run(C, 40.f);
	TestNearlyEqual(TEXT("measured O2 reaches the setting"), C->GetMeasuredOxygen(), 40.f, 1.f);

	C->ToggleO2Enrichment(30.f);
	TestTrue(TEXT("enrichment on"), C->IsO2Enrichment());
	Run(C, 25.f);
	TestTrue(*FString::Printf(TEXT("measured O2 near 100 (%.1f)"), C->GetMeasuredOxygen()), C->GetMeasuredOxygen() > 90.f);
	Run(C, 10.f);
	TestFalse(TEXT("enrichment times out"), C->IsO2Enrichment());
	return true;
}

// The screen: touch a control, then - / + (the knob path), the keypad, Enter, Confirm; windows toggle; limits apply at once.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentTouchAdjustTest, "MedXR.Ventilator.G5.TouchKnobAndKeypad", VentG5Tests::Flags)
bool FVentTouchAdjustTest::RunTest(const FString&)
{
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	UVentScreenViewModel* VM = NewObject<UVentScreenViewModel>(GetTransientPackage());
	VM->SetController(C);
	int32 Retargets = 0;
	VM->OnAdjustTargetChanged.AddLambda([&Retargets]() { ++Retargets; });

	// Windows.
	VM->ToggleWindow(EVentWindow::Controls);
	TestEqual(TEXT("controls open"), (int32)VM->GetOpenWindow(), (int32)EVentWindow::Controls);
	VM->ToggleWindow(EVentWindow::Controls);
	TestEqual(TEXT("touch again closes"), (int32)VM->GetOpenWindow(), (int32)EVentWindow::None);

	// Select PEEP: the knob is retargeted to its range and value.
	const int32 PEEP = VentItem::FromSetting(EVentSetting::PEEP);
	VM->SelectItem(PEEP);
	TestTrue(TEXT("selected"), VM->HasSelection());
	TestEqual(TEXT("knob retargeted"), Retargets, 1);
	float Value = 0.f;
	FMedXRDialRange Range;
	TestTrue(TEXT("selected value"), VM->GetSelectedValue(Value, Range));
	TestEqual(TEXT("PEEP 5"), Value, 5.f);
	TestTrue(TEXT("item shows selected"), VM->GetItem(PEEP)->GetbSelected());

	// Knob / + : proposes.
	VM->StepSelected(1);
	TestEqual(TEXT("pending PEEP 6"), C->GetPendingSetting(EVentSetting::PEEP), 6.f);
	TestTrue(TEXT("amber"), VM->GetbSelPending());
	VM->SetSelectedValue(7.3f); // the knob between detents snaps to the step
	TestEqual(TEXT("knob snaps to 7"), C->GetPendingSetting(EVentSetting::PEEP), 7.f);

	// Keypad: 1 2 Enter.
	VM->PressKey(1);
	VM->PressKey(2);
	TestTrue(TEXT("entering"), VM->GetbEntering());
	TestTrue(TEXT("typed value shown"), VM->GetSelValue().ToString().StartsWith(TEXT("12")));
	VM->PressKey(VentKey::Enter);
	TestFalse(TEXT("entry done"), VM->GetbEntering());
	TestEqual(TEXT("pending PEEP 12"), C->GetPendingSetting(EVentSetting::PEEP), 12.f);
	TestEqual(TEXT("applied PEEP unchanged"), C->GetSettings().PEEP_cmH2O, 5.f);

	// An out-of-range entry is clamped.
	VM->PressKey(9);
	VM->PressKey(9);
	VM->PressKey(VentKey::Enter);
	TestEqual(TEXT("clamped to max"), C->GetPendingSetting(EVentSetting::PEEP), UVentilatorController::GetSettingRange(EVentSetting::PEEP).Max);

	VM->Confirm();
	TestEqual(TEXT("PEEP applied"), C->GetSettings().PEEP_cmH2O, UVentilatorController::GetSettingRange(EVentSetting::PEEP).Max);

	// Alarm limit: applies at once, no Confirm.
	const int32 PHigh = VentItem::FromLimit(EVentAlarmLimit::PressureHigh);
	VM->SelectItem(PHigh);
	VM->PressKey(3);
	VM->PressKey(5);
	VM->PressKey(VentKey::Enter);
	TestEqual(TEXT("Pmax limit 35"), C->GetAlarmLimit(EVentAlarmLimit::PressureHigh), 35.f);
	TestFalse(TEXT("limit is not pending"), C->HasPending());

	// Touching the selected item again deselects; unavailable items cannot be selected.
	VM->SelectItem(PHigh);
	TestFalse(TEXT("deselected"), VM->HasSelection());
	VM->SelectItem(VentItem::FromSetting(EVentSetting::InspPressure)); // (S)CMV: Pcontrol unused
	TestFalse(TEXT("unavailable not selectable"), VM->HasSelection());

	// Modes: choosing one proposes it; the controls follow the mode being set up.
	VM->SelectMode(EVentMode::SPONT);
	TestEqual(TEXT("pending SPONT"), (int32)C->GetPendingMode(), (int32)EVentMode::SPONT);
	VM->SelectItem(VentItem::FromSetting(EVentSetting::PressureSupport));
	TestTrue(TEXT("Psupport selectable for SPONT"), VM->HasSelection());
	VM->Confirm();
	TestEqual(TEXT("SPONT applied"), (int32)C->GetMode(), (int32)EVentMode::SPONT);

	VM->DeinitializeViewModel();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
