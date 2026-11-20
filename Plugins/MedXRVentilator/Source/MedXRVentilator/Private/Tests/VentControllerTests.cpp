#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "VentilatorController.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MedXRVentControllerTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr float FrameDt = 1.f / 72.f;

	/** A bare controller: no owner, no world, no BeginPlay. Logger lookups return null, which the controller tolerates. */
	UVentilatorController* MakeController()
	{
		return NewObject<UVentilatorController>(GetTransientPackage());
	}

	void Run(UVentilatorController* C, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds / FrameDt);
		for (int32 i = 0; i < Frames; ++i)
		{
			C->AdvanceSimulation(FrameDt);
		}
	}

	void StartVentilating(UVentilatorController* C)
	{
		C->TogglePower();       // Off -> Standby
		C->ToggleVentilation(); // Standby -> Ventilating
	}
}

// Propose holds values aside; ConfirmPending applies them all and clears the pending set.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentProposeConfirmTest, "MedXR.Ventilator.Controller.ProposeThenConfirmApplies", MedXRVentControllerTests::Flags)
bool FVentProposeConfirmTest::RunTest(const FString&)
{
	UVentilatorController* C = MedXRVentControllerTests::MakeController();
	const FVentSettings Before = C->GetSettings();

	C->ProposeMode(true);
	C->ProposeTidalVolume(600.f);
	C->ProposeInspPressure(18.f);
	C->ProposePEEP(8.f);
	C->ProposeRespRate(200.f); // clamps like SetRespRate

	TestTrue(TEXT("has pending"), C->HasPending());
	TestTrue(TEXT("mode pending"), C->IsModePending());
	TestTrue(TEXT("Vt pending"), C->IsTidalVolumePending());
	TestTrue(TEXT("PEEP pending"), C->IsPEEPPending());
	TestEqual(TEXT("pending Vt"), C->GetPendingTidalVolume(), 600.f);
	TestEqual(TEXT("pending RR clamped"), C->GetPendingRespRate(), 80.f);
	TestTrue(TEXT("pending mode PC"), C->GetPendingPressureControl());

	TestFalse(TEXT("applied mode unchanged"), C->IsPressureControl());
	TestEqual(TEXT("applied Vt unchanged"), C->GetSettings().TidalVolume_mL, Before.TidalVolume_mL);
	TestEqual(TEXT("applied PEEP unchanged"), C->GetSettings().PEEP_cmH2O, Before.PEEP_cmH2O);
	TestEqual(TEXT("applied RR unchanged"), C->GetSettings().RespRate_bpm, Before.RespRate_bpm);

	C->ConfirmPending();

	TestFalse(TEXT("nothing pending after confirm"), C->HasPending());
	TestTrue(TEXT("mode applied"), C->IsPressureControl());
	TestEqual(TEXT("Vt applied"), C->GetSettings().TidalVolume_mL, 600.f);
	TestEqual(TEXT("Pinsp applied"), C->GetSettings().InspPressure_cmH2O, 18.f);
	TestEqual(TEXT("PEEP applied"), C->GetSettings().PEEP_cmH2O, 8.f);
	TestEqual(TEXT("RR applied"), C->GetSettings().RespRate_bpm, 80.f);

	// Proposing the value already applied is not a pending change.
	C->ProposePEEP(8.f);
	TestFalse(TEXT("same-as-applied is not pending"), C->HasPending());
	return true;
}

// CancelPending drops every proposal and leaves the model untouched.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentCancelPendingTest, "MedXR.Ventilator.Controller.CancelDiscards", MedXRVentControllerTests::Flags)
bool FVentCancelPendingTest::RunTest(const FString&)
{
	UVentilatorController* C = MedXRVentControllerTests::MakeController();
	const FVentSettings Before = C->GetSettings();

	C->ProposeTidalVolume(700.f);
	C->ProposeRespRate(22.f);
	C->ProposeMode(true);
	C->CancelPending();

	TestFalse(TEXT("nothing pending"), C->HasPending());
	TestFalse(TEXT("Vt not pending"), C->IsTidalVolumePending());
	TestEqual(TEXT("pending getter falls back to applied Vt"), C->GetPendingTidalVolume(), Before.TidalVolume_mL);
	TestEqual(TEXT("applied Vt unchanged"), C->GetSettings().TidalVolume_mL, Before.TidalVolume_mL);
	TestEqual(TEXT("applied RR unchanged"), C->GetSettings().RespRate_bpm, Before.RespRate_bpm);
	TestFalse(TEXT("applied mode unchanged"), C->IsPressureControl());

	C->ConfirmPending(); // confirming after a cancel applies nothing
	TestEqual(TEXT("still unchanged after empty confirm"), C->GetSettings().TidalVolume_mL, Before.TidalVolume_mL);
	return true;
}

// With bRequireConfirm, dial input only proposes; without it, dial input applies at once.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentDialRequiresConfirmTest, "MedXR.Ventilator.Controller.DialProposesWhenConfirmRequired", MedXRVentControllerTests::Flags)
bool FVentDialRequiresConfirmTest::RunTest(const FString&)
{
	UVentilatorController* C = MedXRVentControllerTests::MakeController();
	const FVentSettings Before = C->GetSettings();
	TestTrue(TEXT("confirm required by default"), C->bRequireConfirm);

	C->AdjustPrimary(520.f); // VC: primary dial is Vt
	C->AdjustPEEP(10.f);
	C->AdjustRespRate(18.f);
	TestEqual(TEXT("applied Vt unchanged"), C->GetSettings().TidalVolume_mL, Before.TidalVolume_mL);
	TestEqual(TEXT("applied PEEP unchanged"), C->GetSettings().PEEP_cmH2O, Before.PEEP_cmH2O);
	TestEqual(TEXT("pending Vt"), C->GetPendingTidalVolume(), 520.f);
	TestEqual(TEXT("pending RR"), C->GetPendingRespRate(), 18.f);

	// A pending mode change re-targets the primary dial to Pinsp.
	C->AdjustMode(true);
	C->AdjustPrimary(20.f);
	TestTrue(TEXT("Pinsp pending"), C->IsInspPressurePending());
	TestEqual(TEXT("pending Pinsp"), C->GetPendingInspPressure(), 20.f);
	TestEqual(TEXT("pending Vt kept"), C->GetPendingTidalVolume(), 520.f);
	TestFalse(TEXT("applied mode unchanged"), C->IsPressureControl());

	C->CancelPending();
	C->bRequireConfirm = false;
	C->AdjustPEEP(10.f);
	TestEqual(TEXT("immediate PEEP"), C->GetSettings().PEEP_cmH2O, 10.f);
	TestFalse(TEXT("nothing pending when immediate"), C->HasPending());
	return true;
}

// Silence mutes but does not clear; it counts down; a newly raised alarm breaks it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentSilenceTest, "MedXR.Ventilator.Controller.SilenceKeepsAlarmsAndNewAlarmBreaksIt", MedXRVentControllerTests::Flags)
bool FVentSilenceTest::RunTest(const FString&)
{
	using namespace MedXRVentControllerTests;
	UVentilatorController* C = MakeController();

	// Stiff lung + big Vt: peak ~ 5 + 800/15 + 10*0.8 = 66 cmH2O > 40 -> HighPressure only.
	C->SetCompliance(15.f);
	C->SetTidalVolume(800.f);
	StartVentilating(C);
	Run(C, 10.f);
	TestEqual(TEXT("high pressure alarm"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);
	TestTrue(TEXT("audible before silence"), C->IsAlarmAudible());

	C->SilenceAlarms(120.f);
	TestTrue(TEXT("silenced"), C->IsSilenced());
	TestFalse(TEXT("not audible while silenced"), C->IsAlarmAudible());
	TestEqual(TEXT("silence does not clear alarms"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);
	TestEqual(TEXT("state still Alarm"), (int32)C->GetState(), (int32)EVentState::Alarm);

	Run(C, 5.f); // same condition persists over several breaths
	TestTrue(TEXT("still silenced for same alarm"), C->IsSilenced());
	TestTrue(TEXT("countdown running"), C->GetSilenceRemaining() < 120.f && C->GetSilenceRemaining() > 100.f);
	TestEqual(TEXT("alarm still active"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);

	// New condition: disconnect raises Disconnect (and LowPressure) that were not active when silenced.
	C->SetCircuitConnected(false);
	Run(C, 10.f);
	TestTrue(TEXT("disconnect raised"), EnumHasAnyFlags(C->GetActiveAlarms(), EVentAlarm::Disconnect));
	TestFalse(TEXT("new alarm breaks silence"), C->IsSilenced());
	TestTrue(TEXT("audible again"), C->IsAlarmAudible());

	// Silence expires on its own.
	C->SilenceAlarms(1.f);
	Run(C, 1.5f);
	TestFalse(TEXT("silence expired"), C->IsSilenced());
	return true;
}

// Alarms have no hysteresis: a silenced condition that clears and re-raises must not break the silence.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentSilenceFlickerTest, "MedXR.Ventilator.Controller.SilenceSurvivesFlickeringAlarm", MedXRVentControllerTests::Flags)
bool FVentSilenceFlickerTest::RunTest(const FString&)
{
	using namespace MedXRVentControllerTests;
	UVentilatorController* C = MakeController();

	C->SetCompliance(15.f);
	C->SetTidalVolume(800.f); // peak ~66 cmH2O -> HighPressure
	StartVentilating(C);
	Run(C, 10.f);
	TestEqual(TEXT("high pressure alarm"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);

	C->SilenceAlarms(120.f);

	C->SetCompliance(40.f); // peak ~25 cmH2O: HighPressure clears. Vt stays 800 (VC), so LowTidalVolume never trips
	Run(C, 10.f);
	TestEqual(TEXT("alarm cleared"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::None);
	TestTrue(TEXT("still silenced after clear"), C->IsSilenced());

	C->SetCompliance(15.f); // the same condition re-raises
	Run(C, 10.f);
	TestEqual(TEXT("high pressure back"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);
	TestTrue(TEXT("re-raised silenced alarm keeps the silence"), C->IsSilenced());
	TestFalse(TEXT("not audible"), C->IsAlarmAudible());

	// The acknowledged mask is forgotten when the silence ends: let it expire with the alarm cleared, pre-silence with
	// nothing active, and HighPressure coming back must now break the silence.
	C->SetCompliance(40.f);
	Run(C, 121.f);
	TestFalse(TEXT("silence expired"), C->IsSilenced());
	TestEqual(TEXT("cleared before pre-silence"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::None);
	C->SilenceAlarms(120.f);
	C->SetCompliance(15.f);
	Run(C, 10.f);
	TestEqual(TEXT("high pressure raised"), (int32)C->GetActiveAlarms(), (int32)EVentAlarm::HighPressure);
	TestFalse(TEXT("alarm not acknowledged by this silence breaks it"), C->IsSilenced());
	return true;
}

// Priority mapping:Disconnect/HighPressure high, LowVt/LowPressure medium, standby advisory low.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentAlarmPriorityTest, "MedXR.Ventilator.Controller.AlarmPriorityMapping", MedXRVentControllerTests::Flags)
bool FVentAlarmPriorityTest::RunTest(const FString&)
{
	auto P = [](EVentAlarm A) { return (int32)UVentilatorController::GetAlarmPriority(A); };
	TestEqual(TEXT("none"), P(EVentAlarm::None), (int32)EVentAlarmPriority::None);
	TestEqual(TEXT("disconnect"), P(EVentAlarm::Disconnect), (int32)EVentAlarmPriority::High);
	TestEqual(TEXT("high pressure"), P(EVentAlarm::HighPressure), (int32)EVentAlarmPriority::High);
	TestEqual(TEXT("low Vt"), P(EVentAlarm::LowTidalVolume), (int32)EVentAlarmPriority::Medium);
	TestEqual(TEXT("low pressure"), P(EVentAlarm::LowPressure), (int32)EVentAlarmPriority::Medium);
	TestEqual(TEXT("mask takes highest"), P(EVentAlarm::LowPressure | EVentAlarm::Disconnect), (int32)EVentAlarmPriority::High);
	TestEqual(TEXT("int mask form"), (int32)UVentilatorController::GetAlarmPriorityForMask((int32)EVentAlarm::LowTidalVolume), (int32)EVentAlarmPriority::Medium);

	UVentilatorController* C = MedXRVentControllerTests::MakeController();
	TestEqual(TEXT("off: none"), (int32)C->GetHighestAlarmPriority(), (int32)EVentAlarmPriority::None);
	C->TogglePower();
	TestEqual(TEXT("standby: low advisory"), (int32)C->GetHighestAlarmPriority(), (int32)EVentAlarmPriority::Low);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
