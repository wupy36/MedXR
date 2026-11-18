#pragma once

// Pure C++: no UObject, no rendering.
#include "CoreMinimal.h"
#include "Sim/LungModel.h"

enum class EVentAlarm : uint8
{
	None           = 0,
	LowPressure    = 1 << 0,
	HighPressure   = 1 << 1,
	LowTidalVolume = 1 << 2,
	Disconnect     = 1 << 3,
};
ENUM_CLASS_FLAGS(EVentAlarm);

struct FVentAlarmLimits
{
	float LowPeakPressure_cmH2O = 10.f;
	float HighPeakPressure_cmH2O = 40.f;
	float LowExhaledVtFraction = 0.6f;   // of the set Vt (VC) or the expected Vt (PC)
	float LowExhaledVtAbsolute_mL = 150.f;
	float DisconnectPressure_cmH2O = 2.f;
};

/**
 * Per-breath peak pressure and exhaled tidal volume. Evaluated once per breath, the way real ventilators
 * alarm, so a single noisy sample never raises an alarm.
 */
struct FVentAlarmTracker
{
	float PeakPaw = 0.f;
	float MaxVolume = 0.f;
	float LastVolume = 0.f;
	bool bHaveBreath = false;
	bool bBreathEnded = false;

	// Results of the last completed breath.
	float LastPeakPaw = 0.f;
	float LastExhaledVt_mL = 0.f;

	void Accumulate(const FVentSample& S)
	{
		if (S.bBreathStart && bHaveBreath)
		{
			LastPeakPaw = PeakPaw;
			LastExhaledVt_mL = FMath::Max(0.f, MaxVolume - LastVolume);
			bBreathEnded = true;
			PeakPaw = S.Paw_cmH2O;
			MaxVolume = S.Volume_mL;
		}
		else
		{
			PeakPaw = FMath::Max(PeakPaw, S.Paw_cmH2O);
			MaxVolume = FMath::Max(MaxVolume, S.Volume_mL);
		}
		bHaveBreath = true;
		LastVolume = S.Volume_mL;
	}

	/** Forget the breath in progress (e.g. on disconnect) so the next breath end reflects the new condition. */
	void ResetCurrentBreath()
	{
		PeakPaw = 0.f;
		MaxVolume = LastVolume;
	}

	bool ConsumeBreathEnd()
	{
		const bool b = bBreathEnded;
		bBreathEnded = false;
		return b;
	}

	static float ExpectedVt_mL(const FVentSettings& Set, const FLungParams& Lung)
	{
		return Set.Mode == EVentMode::VolumeControl ? Set.TidalVolume_mL : Lung.Compliance_mL_per_cmH2O * Set.InspPressure_cmH2O;
	}

	EVentAlarm Evaluate(const FVentAlarmLimits& L, const FVentSettings& Set, float ExpectedVt) const
	{
		EVentAlarm A = EVentAlarm::None;
		if (LastPeakPaw < L.DisconnectPressure_cmH2O)
		{
			A |= EVentAlarm::Disconnect;
		}
		if (LastPeakPaw < L.LowPeakPressure_cmH2O)
		{
			A |= EVentAlarm::LowPressure;
		}
		if (LastPeakPaw > L.HighPeakPressure_cmH2O)
		{
			A |= EVentAlarm::HighPressure;
		}
		const float LowVt = FMath::Max(L.LowExhaledVtAbsolute_mL, ExpectedVt * L.LowExhaledVtFraction);
		if (LastExhaledVt_mL < LowVt)
		{
			A |= EVentAlarm::LowTidalVolume;
		}
		return A;
	}
};
