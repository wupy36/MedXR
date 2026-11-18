#include "Misc/AutomationTest.h"
#include "Sim/LungModel.h"
#include "Sim/VentAlarms.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MedXRVentTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr float Dt = 0.01f;
}

// Pressure control, long inspiration (3 s = 6 time constants): Vt -> C * Pinsp (analytic: C*P*(1 - e^-6) = 99.75%).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLungPCPlateauTest, "MedXR.Ventilator.PressureControlPlateau", MedXRVentTests::Flags)
bool FLungPCPlateauTest::RunTest(const FString&)
{
	FLungModel M;
	M.Set.Mode = EVentMode::PressureControl;
	M.Set.InspTime_s = 3.f;
	M.Set.RespRate_bpm = 10.f;
	for (int32 i = 0; i < 299; ++i)
	{
		M.Step(MedXRVentTests::Dt, i * MedXRVentTests::Dt);
	}
	const float Expected = M.Lung.Compliance_mL_per_cmH2O * M.Set.InspPressure_cmH2O;
	TestNearlyEqual(TEXT("PC tidal volume"), M.Volume_mL, Expected, 0.01f * Expected);
	return true;
}

// Volume control, end of inspiration: Paw = PEEP + Vt/C + R*Flow.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLungVCPeakPressureTest, "MedXR.Ventilator.VolumeControlPeakPressure", MedXRVentTests::Flags)
bool FLungVCPeakPressureTest::RunTest(const FString&)
{
	FLungModel M;
	M.Set.Mode = EVentMode::VolumeControl;
	M.Set.TidalVolume_mL = 500.f;
	M.Set.InspTime_s = 1.f;
	M.Set.RespRate_bpm = 12.f;

	float Peak = 0.f;
	for (int32 i = 0; i < 100; ++i)
	{
		const FVentSample S = M.Step(MedXRVentTests::Dt, i * MedXRVentTests::Dt);
		if (S.bInsp)
		{
			Peak = FMath::Max(Peak, S.Paw_cmH2O);
		}
	}

	const float FlowLps = (M.Set.TidalVolume_mL / M.Set.InspTime_s) * 0.001f;
	const float Expected = M.Set.PEEP_cmH2O + M.Set.TidalVolume_mL / M.Lung.Compliance_mL_per_cmH2O + M.Lung.Resistance_cmH2O_per_L_s * FlowLps;
	TestNearlyEqual(TEXT("VC peak pressure"), Peak, Expected, 0.02f * Expected);
	return true;
}

// Short expiratory time (< 3 RC) traps volume: auto-PEEP appears without being modelled explicitly.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLungAutoPEEPTest, "MedXR.Ventilator.AutoPEEPEmerges", MedXRVentTests::Flags)
bool FLungAutoPEEPTest::RunTest(const FString&)
{
	FLungModel M;
	M.Lung.Resistance_cmH2O_per_L_s = 20.f; // RC = 1.0 s
	M.Set.RespRate_bpm = 30.f;              // 2 s period, 1 s insp -> 1 s exp = 1 RC
	M.Set.InspTime_s = 1.f;

	float EndExpVolume = 0.f;
	for (int32 i = 0; i < 3000; ++i)
	{
		const FVentSample S = M.Step(MedXRVentTests::Dt, i * MedXRVentTests::Dt);
		if (S.bBreathStart)
		{
			EndExpVolume = S.Volume_mL;
		}
	}
	AddInfo(FString::Printf(TEXT("End-expiratory trapped volume: %.1f mL (auto-PEEP %.1f cmH2O)"), EndExpVolume, EndExpVolume / M.Lung.Compliance_mL_per_cmH2O));
	TestTrue(TEXT("trapped volume > 50 mL"), EndExpVolume > 50.f);
	return true;
}

// Disconnect raises Disconnect + LowPressure at the first breath end after the disconnect.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentDisconnectAlarmTest, "MedXR.Ventilator.DisconnectAlarmWithinOneBreath", MedXRVentTests::Flags)
bool FVentDisconnectAlarmTest::RunTest(const FString&)
{
	FLungModel M;
	FVentAlarmTracker Tracker;
	const FVentAlarmLimits Limits;

	float T = 0.f;
	auto Run = [&](float Seconds, TFunctionRef<void(EVentAlarm)> OnBreathEnd)
	{
		const int32 Steps = FMath::RoundToInt(Seconds / MedXRVentTests::Dt);
		for (int32 i = 0; i < Steps; ++i)
		{
			T += MedXRVentTests::Dt;
			Tracker.Accumulate(M.Step(MedXRVentTests::Dt, T));
			if (Tracker.ConsumeBreathEnd())
			{
				OnBreathEnd(Tracker.Evaluate(Limits, M.Set, M.Set.TidalVolume_mL));
			}
		}
	};

	EVentAlarm Last = EVentAlarm::None;
	Run(20.f, [&](EVentAlarm A) { Last = A; });
	TestEqual(TEXT("no alarms while connected"), (int32)Last, (int32)EVentAlarm::None);

	// Disconnect mid-inspiration.
	M.bCircuitConnected = false;
	Tracker.ResetCurrentBreath();
	const float DisconnectAt = T;
	float FirstAlarmAt = -1.f;
	Run(10.f, [&](EVentAlarm A)
	{
		if (FirstAlarmAt < 0.f && EnumHasAllFlags(A, EVentAlarm::Disconnect | EVentAlarm::LowPressure))
		{
			FirstAlarmAt = T;
		}
	});

	TestTrue(TEXT("disconnect alarm raised"), FirstAlarmAt > 0.f);
	TestTrue(TEXT("within one breath period"), FirstAlarmAt - DisconnectAt <= M.Set.Period_s() + MedXRVentTests::Dt);

	// Reconnect clears it.
	M.bCircuitConnected = true;
	Tracker.ResetCurrentBreath();
	Run(10.f, [&](EVentAlarm A) { Last = A; });
	TestEqual(TEXT("alarms clear after reconnect"), (int32)Last, (int32)EVentAlarm::None);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
