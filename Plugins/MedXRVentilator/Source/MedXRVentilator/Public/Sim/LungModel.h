#pragma once

// Pure C++: no UObject, no rendering. Only CoreMinimal for FMath.
#include "CoreMinimal.h"

/**
 * Single-compartment lung, equation of motion:  Paw = PEEP + V/C + R * Flow
 * Units: C in mL/cmH2O, R in cmH2O/(L/s), flow in L/s, volume in mL above end-expiratory volume.
 *
 * Assumptions (state these in the demo): linear C and R, one compartment, no patient effort or triggering,
 * square flow in volume control, ideal pressure source in pressure control, passive exhalation to PEEP.
 * With defaults R*C = 0.5 s, so explicit Euler at 100 Hz (dt/tau = 0.02) is stable and accurate.
 * If expiratory time < ~3*R*C, volume does not return to zero and auto-PEEP appears on its own.
 */
enum class EVentMode : uint8
{
	VolumeControl,
	PressureControl,
};

struct FLungParams
{
	float Compliance_mL_per_cmH2O = 50.f;
	float Resistance_cmH2O_per_L_s = 10.f;

	/** Fraction (0..1) of inspiratory flow lost at the airway (cuff leak). */
	float LeakFraction = 0.f;

	/** Time constant in seconds: R [cmH2O/(L/s)] * C [mL/cmH2O] / 1000. */
	float TimeConstant_s() const { return Resistance_cmH2O_per_L_s * Compliance_mL_per_cmH2O * 0.001f; }
};

struct FVentSettings
{
	EVentMode Mode = EVentMode::VolumeControl;
	float TidalVolume_mL = 450.f;
	float InspPressure_cmH2O = 15.f; // above PEEP
	float PEEP_cmH2O = 5.f;
	float RespRate_bpm = 14.f;
	float InspTime_s = 1.0f;

	float Period_s() const { return 60.f / FMath::Max(RespRate_bpm, 1.f); }

	/** Inspiratory time clamped so expiration always exists. */
	float EffectiveInspTime_s() const { return FMath::Min(InspTime_s, Period_s() * 0.9f); }
};

struct FVentSample
{
	float T = 0.f;
	float Paw_cmH2O = 0.f;
	float Flow_L_s = 0.f;
	float Volume_mL = 0.f;
	bool bInsp = false;
	bool bBreathStart = false;
};

struct FLungModel
{
	FLungParams Lung;
	FVentSettings Set;
	float Volume_mL = 0.f;
	float CycleT = 0.f;
	bool bCircuitConnected = true;

	FVentSample Step(float Dt, float Now)
	{
		const float Period = Set.Period_s();
		const float PrevCycleT = CycleT;
		CycleT = FMath::Fmod(CycleT + Dt, Period);

		FVentSample S;
		S.T = Now;
		S.bBreathStart = CycleT < PrevCycleT; // wrapped: a new breath began this step
		S.bInsp = CycleT < Set.EffectiveInspTime_s();

		const float R = FMath::Max(Lung.Resistance_cmH2O_per_L_s, 0.1f);
		const float C = FMath::Max(Lung.Compliance_mL_per_cmH2O, 1.f);
		const float Pel = Volume_mL / C;

		if (!bCircuitConnected) // lung drains to atmosphere, the ventilator sees no pressure
		{
			Volume_mL = FMath::Max(0.f, Volume_mL - (Pel / R) * 1000.f * Dt);
			S.Volume_mL = Volume_mL;
			return S;
		}

		float Flow;
		if (S.bInsp)
		{
			Flow = (Set.Mode == EVentMode::VolumeControl)
				? (Set.TidalVolume_mL / Set.EffectiveInspTime_s()) * 0.001f // square flow, L/s
				: FMath::Max(0.f, (Set.InspPressure_cmH2O - Pel) / R);     // decelerating flow
		}
		else
		{
			Flow = -Pel / R; // passive exhale to PEEP
		}

		// A leak steals part of the inspiratory flow before it reaches the lung.
		const float LungFlow = (Flow > 0.f) ? Flow * (1.f - FMath::Clamp(Lung.LeakFraction, 0.f, 1.f)) : Flow;

		Volume_mL = FMath::Max(0.f, Volume_mL + LungFlow * 1000.f * Dt);
		S.Paw_cmH2O = Set.PEEP_cmH2O + Pel + R * LungFlow;
		S.Flow_L_s = Flow;
		S.Volume_mL = Volume_mL;
		return S;
	}
};
