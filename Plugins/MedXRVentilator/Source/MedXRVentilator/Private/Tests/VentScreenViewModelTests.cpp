#include "Misc/AutomationTest.h"
#include "UI/VentGuideViewModel.h"
#include "UI/VentScreenViewModel.h"
#include "UObject/Package.h"
#include "VentilatorController.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VentScreenVMTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr float FrameDt = 1.f / 72.f;

	/** A bare controller and a screen viewmodel bound to it. No world: logger and training subsystem are null. */
	struct FRig
	{
		UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
		UVentScreenViewModel* VM = NewObject<UVentScreenViewModel>(GetTransientPackage());

		FRig() { VM->SetController(C); }
		~FRig() { VM->DeinitializeViewModel(); } // stops the core ticker

		void Run(float Seconds)
		{
			const int32 Frames = FMath::CeilToInt(Seconds / FrameDt);
			for (int32 i = 0; i < Frames; ++i)
			{
				C->AdvanceSimulation(FrameDt);
			}
			VM->Poll(0.f);
		}
	};

	int32 S(EMedXRVitalState State) { return (int32)State; }
	int32 P(EMedXRAlarmPriority Priority) { return (int32)Priority; }
}

// Pending settings show as Changed with a setpoint; Confirm applies them and shows Confirmed for ~2 s; Cancel clears.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentVMPendingTest, "MedXR.Ventilator.ScreenVM.PendingShowsChangedThenConfirmed", VentScreenVMTests::Flags)
bool FVentVMPendingTest::RunTest(const FString&)
{
	using namespace VentScreenVMTests;
	FRig R;
	TestFalse(TEXT("nothing pending"), R.VM->GetbHasPending());
	TestEqual(TEXT("PEEP normal"), S(R.VM->GetPEEP()->GetState()), S(EMedXRVitalState::Normal));

	R.C->AdjustPEEP(8.f); // bRequireConfirm: proposes; OnPendingChanged refreshes the VM
	TestTrue(TEXT("pending"), R.VM->GetbHasPending());
	TestTrue(TEXT("confirm enabled"), R.VM->CanConfirm());
	TestEqual(TEXT("PEEP changed"), S(R.VM->GetPEEP()->GetState()), S(EMedXRVitalState::Changed));
	TestEqual(TEXT("PEEP setpoint"), R.VM->GetPEEP()->GetSetpoint().ToString(), FString(TEXT("8"))); // the readout adds "set"
	TestEqual(TEXT("PEEP value still applied"), R.VM->GetPEEP()->GetValue().ToString(), FString(TEXT("5")));
	TestEqual(TEXT("RR untouched"), S(R.VM->GetRespRate()->GetState()), S(EMedXRVitalState::Normal));

	R.VM->Confirm();
	TestEqual(TEXT("PEEP applied"), R.C->GetSettings().PEEP_cmH2O, 8.f);
	TestFalse(TEXT("nothing pending after confirm"), R.VM->GetbHasPending());
	TestEqual(TEXT("PEEP confirmed"), S(R.VM->GetPEEP()->GetState()), S(EMedXRVitalState::Confirmed));
	TestTrue(TEXT("setpoint cleared"), R.VM->GetPEEP()->GetSetpoint().IsEmpty());
	R.VM->Poll(UVentScreenViewModel::ConfirmedSeconds + 0.1f);
	TestEqual(TEXT("confirmed fades to normal"), S(R.VM->GetPEEP()->GetState()), S(EMedXRVitalState::Normal));

	R.C->AdjustRespRate(20.f);
	TestEqual(TEXT("RR changed"), S(R.VM->GetRespRate()->GetState()), S(EMedXRVitalState::Changed));
	R.VM->Cancel();
	TestEqual(TEXT("RR normal after cancel"), S(R.VM->GetRespRate()->GetState()), S(EMedXRVitalState::Normal));
	TestEqual(TEXT("RR not applied"), R.C->GetSettings().RespRate_bpm, 14.f);

	// A pending mode change marks both VT and Pinsp: the primary parameter is about to change.
	R.C->AdjustMode(true);
	TestEqual(TEXT("VT changed by mode"), S(R.VM->GetTidalVolume()->GetState()), S(EMedXRVitalState::Changed));
	TestEqual(TEXT("Pinsp changed by mode"), S(R.VM->GetInspPressure()->GetState()), S(EMedXRVitalState::Changed));
	TestFalse(TEXT("Pinsp setpoint shown for PC"), R.VM->GetInspPressure()->GetSetpoint().IsEmpty());
	TestTrue(TEXT("VT setpoint hidden for PC"), R.VM->GetTidalVolume()->GetSetpoint().IsEmpty());
	return true;
}

// Priority mapping, the standby advisory and an active high alarm on the banner and on the vitals involved.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentVMAlarmTest, "MedXR.Ventilator.ScreenVM.AlarmMapping", VentScreenVMTests::Flags)
bool FVentVMAlarmTest::RunTest(const FString&)
{
	using namespace VentScreenVMTests;
	TestEqual(TEXT("high"), P(UVentScreenViewModel::ToUIPriority(EVentAlarmPriority::High)), P(EMedXRAlarmPriority::High));
	TestEqual(TEXT("medium"), P(UVentScreenViewModel::ToUIPriority(EVentAlarmPriority::Medium)), P(EMedXRAlarmPriority::Medium));
	TestEqual(TEXT("low"), P(UVentScreenViewModel::ToUIPriority(EVentAlarmPriority::Low)), P(EMedXRAlarmPriority::Low));
	TestEqual(TEXT("none"), P(UVentScreenViewModel::ToUIPriority(EVentAlarmPriority::None)), P(EMedXRAlarmPriority::None));

	FRig R;
	TestEqual(TEXT("off: no banner"), P(R.VM->GetAlarm()->GetPriority()), P(EMedXRAlarmPriority::None));

	R.C->TogglePower();
	TestEqual(TEXT("standby: low advisory"), P(R.VM->GetAlarm()->GetPriority()), P(EMedXRAlarmPriority::Low));
	TestFalse(TEXT("advisory cannot be silenced"), R.VM->GetAlarm()->GetbCanSilence());
	TestFalse(TEXT("advisory has a title"), R.VM->GetAlarm()->GetTitle().IsEmpty());

	// Stiff lung + big Vt: HighPressure.
	R.C->SetCompliance(15.f);
	R.C->SetTidalVolume(800.f);
	R.C->ToggleVentilation();
	R.Run(10.f);
	TestEqual(TEXT("high pressure -> high banner"), P(R.VM->GetAlarm()->GetPriority()), P(EMedXRAlarmPriority::High));
	TestEqual(TEXT("banner title"), R.VM->GetAlarm()->GetTitle().ToString(), FString(TEXT("High airway pressure")));
	TestTrue(TEXT("can silence"), R.VM->GetAlarm()->GetbCanSilence());
	TestEqual(TEXT("Ppeak in alarm"), S(R.VM->GetPeakPressure()->GetState()), S(EMedXRVitalState::Alarm));
	TestEqual(TEXT("PEEP not involved"), S(R.VM->GetPEEP()->GetState()), S(EMedXRVitalState::Normal));
	TestTrue(TEXT("status says alarm"), R.VM->GetStatus().ToString().Contains(TEXT("ALARM")));

	// The waveform source has data, right-anchored in 0..1.
	FMedXRWaveformData Data;
	TestTrue(TEXT("pressure data"), R.VM->GetWaveformData(EMedXRWaveChannel::Pressure, Data));
	if (Data.Points.Num() > 1)
	{
		TestTrue(TEXT("newest at the right edge"), FMath::IsNearlyEqual(Data.Points.Last().X, 1.f, 1e-3f));
		TestTrue(TEXT("oldest inside the graph"), Data.Points[0].X >= -1e-3f);
		TestEqual(TEXT("pressure baseline is PEEP"), Data.Baseline, R.C->GetSettings().PEEP_cmH2O);
	}
	TestTrue(TEXT("flow data"), R.VM->GetWaveformData(EMedXRWaveChannel::Flow, Data));
	TestTrue(TEXT("flow is bipolar"), Data.MinValue < 0.f && Data.MaxValue > 0.f);
	return true;
}

// The banner's Silence silences the controller; the banner shows it; a new alarm un-silences it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentVMSilenceTest, "MedXR.Ventilator.ScreenVM.SilenceState", VentScreenVMTests::Flags)
bool FVentVMSilenceTest::RunTest(const FString&)
{
	using namespace VentScreenVMTests;
	FRig R;
	R.C->SetCompliance(15.f);
	R.C->SetTidalVolume(800.f);
	R.C->TogglePower();
	R.C->ToggleVentilation();
	R.Run(10.f);

	R.VM->GetAlarm()->Silence(); // the banner button's command
	TestTrue(TEXT("controller silenced"), R.C->IsSilenced());
	TestTrue(TEXT("banner shows silenced"), R.VM->GetAlarm()->GetbSilenced());
	TestTrue(TEXT("120 s"), FMath::IsNearlyEqual(R.C->GetSilenceRemaining(), UVentScreenViewModel::SilenceSeconds));
	TestTrue(TEXT("body shows countdown"), R.VM->GetAlarm()->GetBody().ToString().Contains(TEXT("Silenced for 2:00")));
	TestEqual(TEXT("alarm stays"), P(R.VM->GetAlarm()->GetPriority()), P(EMedXRAlarmPriority::High));

	R.C->SetCircuitConnected(false);
	R.Run(10.f);
	TestFalse(TEXT("new alarm un-silences"), R.VM->GetAlarm()->GetbSilenced());
	TestEqual(TEXT("disconnect title"), R.VM->GetAlarm()->GetTitle().ToString(), FString(TEXT("Circuit disconnected")));
	TestEqual(TEXT("VT in alarm on disconnect"), S(R.VM->GetTidalVolume()->GetState()), S(EMedXRVitalState::Alarm));
	return true;
}

// The six guide steps advance on the controller's state; Practice hides the body; Assess hides the guide until the end.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentGuideStepsTest, "MedXR.Ventilator.Guide.SixStepsAndModes", VentScreenVMTests::Flags)
bool FVentGuideStepsTest::RunTest(const FString&)
{
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	UVentGuideViewModel* G = NewObject<UVentGuideViewModel>(GetTransientPackage());
	G->SetTrainingMode(EMedXRTrainingMode::Learn);
	G->SetHasScenario(true);
	G->SetController(C);
	int32 RunRequests = 0;
	G->OnRunScenario.AddLambda([&RunRequests]() { ++RunRequests; });

	TestEqual(TEXT("step 1"), G->GetCurrentStep(), 0);
	TestFalse(TEXT("learn: body shown"), G->GetStep()->GetBody().IsEmpty());
	TestNull(TEXT("no snap feedback"), G->GetSnap());

	C->TogglePower();
	TestEqual(TEXT("power on -> step 2"), G->GetCurrentStep(), 1);
	G->GetStep()->Primary(); // keep VC
	TestEqual(TEXT("mode kept -> step 3"), G->GetCurrentStep(), 2);

	C->AdjustTidalVolume(420.f);
	TestEqual(TEXT("proposed only: still step 3"), G->GetCurrentStep(), 2);
	C->ConfirmPending();
	TestEqual(TEXT("VT 420 confirmed -> step 4"), G->GetCurrentStep(), 3);

	C->AdjustRespRate(16.f);
	C->AdjustPEEP(8.f);
	C->ConfirmPending();
	TestEqual(TEXT("RR/PEEP -> step 5"), G->GetCurrentStep(), 4);

	C->ToggleVentilation();
	TestEqual(TEXT("start -> step 6"), G->GetCurrentStep(), 5);
	G->GetStep()->Primary();
	TestEqual(TEXT("run scenario requested"), RunRequests, 1);

	C->OnScenarioFinished.Broadcast(1, 1);
	TestTrue(TEXT("finished"), G->IsFinished());
	TestTrue(TEXT("results shown"), G->GetStep()->GetBody().ToString().Contains(TEXT("1 of 1")));

	// Practice: body behind Hint.
	UVentilatorController* C2 = NewObject<UVentilatorController>(GetTransientPackage());
	UVentGuideViewModel* G2 = NewObject<UVentGuideViewModel>(GetTransientPackage());
	G2->SetTrainingMode(EMedXRTrainingMode::Practice);
	G2->SetController(C2);
	TestTrue(TEXT("practice: body hidden"), G2->GetStep()->GetBody().IsEmpty());
	TestFalse(TEXT("practice: hint offered"), G2->GetStep()->GetSecondaryLabel().IsEmpty());
	G2->GetStep()->Secondary();
	TestFalse(TEXT("practice: hint shows body"), G2->GetStep()->GetBody().IsEmpty());

	// Assess: hidden until the results.
	G2->SetTrainingMode(EMedXRTrainingMode::Assess);
	TestFalse(TEXT("assess: hidden"), G2->GetbVisible());

	G->DeinitializeViewModel();
	G2->DeinitializeViewModel();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
