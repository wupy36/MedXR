#pragma once

// Pure C++: no UObject, no rendering. Only CoreMinimal for FMath.
#include "CoreMinimal.h"

/**
 * Single-compartment lung, equation of motion:  Paw + Pmus = PEEP + V/C + R * Flow
 * Units: C in mL/cmH2O, R in cmH2O/(L/s), flow in L/s, volume in mL above end-expiratory volume, Pmus (the patient's
 * inspiratory muscle pressure) in cmH2O, positive while breathing in.
 *
 * Assumptions (state these in the demo): linear C and R, one compartment, square flow in volume control, ideal pressure
 * source in pressure control and pressure support, passive exhalation to PEEP, a half-sine patient effort at the
 * patient's own rate, flow triggering and flow cycling (ETS) as on Hamilton ventilators.
 * With defaults R*C = 0.5 s, so explicit Euler at 100 Hz (dt/tau = 0.02) is stable and accurate.
 * If expiratory time < ~3*R*C, volume does not return to zero and auto-PEEP appears on its own (and, as in patients,
 * makes triggering harder: the effort must first overcome the trapped elastic pressure).
 */
enum class EVentMode : uint8
{
	/** (S)CMV: volume-controlled mandatory breaths; a patient trigger brings the next one forward. */
	VolumeControl,
	/** P-CMV: pressure-controlled mandatory breaths, likewise patient-triggerable. */
	PressureControl,
	/** SIMV: volume-controlled mandatory breaths at the set rate, pressure-supported spontaneous breaths between them. */
	SIMV,
	/** P-SIMV: as SIMV with pressure-controlled mandatory breaths. */
	PSIMV,
	/** SPONT: every breath is patient-triggered and pressure-supported (CPAP when Psupport is 0). No mandatory breaths. */
	SPONT,
};

namespace VentMode
{
	inline bool IsVolume(EVentMode M)       { return M == EVentMode::VolumeControl || M == EVentMode::SIMV; }
	inline bool IsPressure(EVentMode M)     { return M == EVentMode::PressureControl || M == EVentMode::PSIMV; }
	inline bool IsSIMV(EVentMode M)         { return M == EVentMode::SIMV || M == EVentMode::PSIMV; }
	inline bool HasMandatory(EVentMode M)   { return M != EVentMode::SPONT; }
	/** Spontaneous breaths get pressure support (and end on ETS). */
	inline bool HasSupport(EVentMode M)     { return IsSIMV(M) || M == EVentMode::SPONT; }
}

struct FLungParams
{
	float Compliance_mL_per_cmH2O = 50.f;
	float Resistance_cmH2O_per_L_s = 10.f;

	/** Fraction (0..1) of inspiratory flow lost at the airway (cuff leak). */
	float LeakFraction = 0.f;

	/** The patient's own breathing: rate (0 = none, e.g. sedated) and peak inspiratory muscle pressure. */
	float SpontRate_bpm = 0.f;
	float Effort_cmH2O = 0.f;

	/** Time constant in seconds: R [cmH2O/(L/s)] * C [mL/cmH2O] / 1000. */
	float TimeConstant_s() const { return Resistance_cmH2O_per_L_s * Compliance_mL_per_cmH2O * 0.001f; }
};

/** The settings a learner adjusts (besides the mode), for generic code such as the screen's controls and the knob. */
enum class EVentSetting : uint8
{
	TidalVolume,
	InspPressure,
	PressureSupport,
	RespRate,
	PEEP,
	Oxygen,
	InspTime,
	FlowTrigger,
	ETS,
	Count
};

struct FVentSettings
{
	EVentMode Mode = EVentMode::VolumeControl;
	float TidalVolume_mL = 450.f;
	float InspPressure_cmH2O = 15.f;     // Pcontrol, above PEEP
	float PEEP_cmH2O = 5.f;
	float RespRate_bpm = 14.f;
	float InspTime_s = 1.0f;
	float Oxygen_pct = 50.f;
	float PressureSupport_cmH2O = 10.f;  // Psupport, above PEEP, for spontaneous breaths
	float FlowTrigger_L_min = 2.f;
	float ETS_pct = 25.f;                // a spontaneous breath ends when flow falls to this % of its peak
	bool bSigh = false;                  // every SighEvery-th mandatory breath is bigger

	float Period_s() const { return 60.f / FMath::Max(RespRate_bpm, 1.f); }

	/** Inspiratory time clamped so expiration always exists. */
	float EffectiveInspTime_s() const { return FMath::Min(InspTime_s, Period_s() * 0.9f); }

	float& Value(EVentSetting S)
	{
		switch (S)
		{
		case EVentSetting::TidalVolume:     return TidalVolume_mL;
		case EVentSetting::InspPressure:    return InspPressure_cmH2O;
		case EVentSetting::PressureSupport: return PressureSupport_cmH2O;
		case EVentSetting::RespRate:        return RespRate_bpm;
		case EVentSetting::PEEP:            return PEEP_cmH2O;
		case EVentSetting::Oxygen:          return Oxygen_pct;
		case EVentSetting::InspTime:        return InspTime_s;
		case EVentSetting::FlowTrigger:     return FlowTrigger_L_min;
		case EVentSetting::ETS:             default: return ETS_pct;
		}
	}
	float Value(EVentSetting S) const { return const_cast<FVentSettings*>(this)->Value(S); }
};

struct FVentSample
{
	float T = 0.f;
	float Paw_cmH2O = 0.f;
	float Flow_L_s = 0.f;
	float Volume_mL = 0.f;
	bool bInsp = false;
	bool bBreathStart = false;
	/** The breath this sample belongs to is a spontaneous (pressure-supported) one. */
	bool bSpontaneous = false;
	/** The breath this sample belongs to was started by the patient (or a manual breath), not by the timer. */
	bool bTriggered = false;
};

struct FLungModel
{
	static constexpr int32 SighEvery = 50;
	static constexpr float SighVolumeFactor = 1.5f;
	static constexpr float SighPressure_cmH2O = 10.f;
	static constexpr float MaxSpontInspTime_s = 3.f;
	/** No trigger in the first part of expiration (as on real ventilators): avoids double-triggering. */
	static constexpr float TriggerLockout_s = 0.3f;

	FLungParams Lung;
	FVentSettings Set;
	float Volume_mL = 0.f;
	bool bCircuitConnected = true;

	// ---- Breath state ----
	bool bStarted = false;
	bool bBreathInsp = false;
	bool bSpontBreath = false;
	bool bTriggeredBreath = false;
	bool bSighBreath = false;
	/** Seconds since the current breath started, since the last mandatory breath started, and since expiration began. */
	float BreathT = 0.f;
	float SinceMandatory = 0.f;
	float ExpT = 0.f;
	float PeakSpontFlow = 0.f;
	float LastFlow = 0.f;
	int32 MandatoryCount = 0;
	bool bManualRequest = false;
	float EffortT = 0.f;

	/** A mandatory breath at the next chance (after the expiratory lockout). */
	void RequestManualBreath() { bManualRequest = true; }

	/** The patient's muscle pressure now: a half-sine over the first 40% of each patient breath (at most 1.2 s). */
	float AdvanceEffort(float Dt)
	{
		if (Lung.SpontRate_bpm <= 0.f || Lung.Effort_cmH2O <= 0.f)
		{
			EffortT = 0.f;
			return 0.f;
		}
		const float P = 60.f / FMath::Max(Lung.SpontRate_bpm, 1.f);
		EffortT = FMath::Fmod(EffortT + Dt, P);
		const float Ti = FMath::Min(1.2f, 0.4f * P);
		return EffortT < Ti ? Lung.Effort_cmH2O * FMath::Sin(UE_PI * EffortT / Ti) : 0.f;
	}

	FVentSample Step(float Dt, float Now)
	{
		FVentSample S;
		S.T = Now;

		const float Pmus = AdvanceEffort(Dt);
		const float R = FMath::Max(Lung.Resistance_cmH2O_per_L_s, 0.1f);
		const float C = FMath::Max(Lung.Compliance_mL_per_cmH2O, 1.f);
		const float Pel = Volume_mL / C;
		const EVentMode Mode = Set.Mode;

		auto StartBreath = [&](bool bSpont, bool bTriggered)
		{
			BreathT = 0.f;
			ExpT = 0.f;
			bBreathInsp = true;
			bSpontBreath = bSpont;
			bTriggeredBreath = bTriggered;
			PeakSpontFlow = 0.f;
			if (!bSpont)
			{
				SinceMandatory = 0.f;
				++MandatoryCount;
				bSighBreath = Set.bSigh && MandatoryCount % SighEvery == 0;
			}
			else
			{
				bSighBreath = false;
			}
			S.bBreathStart = true;
		};

		if (!bStarted)
		{
			bStarted = true;
			if (VentMode::HasMandatory(Mode))
			{
				StartBreath(false, false);
			}
			else
			{
				bBreathInsp = false; // SPONT: wait for the patient
				ExpT = TriggerLockout_s;
			}
		}
		else
		{
			BreathT += Dt;
			SinceMandatory += Dt;

			// End of inspiration: time-cycled for mandatory breaths, flow-cycled (ETS) for spontaneous ones.
			if (bBreathInsp)
			{
				bool bEnd;
				if (bSpontBreath)
				{
					const bool bFlowFell = BreathT > 0.15f && LastFlow <= PeakSpontFlow * FMath::Clamp(Set.ETS_pct, 1.f, 90.f) * 0.01f;
					bEnd = bFlowFell || BreathT >= MaxSpontInspTime_s || !bCircuitConnected;
				}
				else
				{
					bEnd = BreathT >= Set.EffectiveInspTime_s();
				}
				if (bEnd)
				{
					bBreathInsp = false;
					ExpT = 0.f;
				}
			}
			else
			{
				ExpT += Dt;
			}

			// A new breath: manual, patient-triggered or time-triggered.
			if (!bBreathInsp)
			{
				const float PatientFlow_L_min = (Pmus - Pel) / R * 60.f;
				const bool bTrigger = bCircuitConnected && ExpT >= TriggerLockout_s && Pmus > 0.f && PatientFlow_L_min > Set.FlowTrigger_L_min;
				const float Period = Set.Period_s();
				if (bManualRequest && ExpT >= 0.2f)
				{
					bManualRequest = false;
					StartBreath(false, true);
				}
				else if (bTrigger)
				{
					if (Mode == EVentMode::SPONT)
					{
						StartBreath(true, true);
					}
					else if (VentMode::IsSIMV(Mode))
					{
						// The first trigger late in the SIMV cycle gets the mandatory breath; earlier ones are supported.
						StartBreath(SinceMandatory < 0.75f * Period, true);
					}
					else
					{
						StartBreath(false, true); // assist: the patient brings the mandatory breath forward
					}
				}
				else if (VentMode::IsSIMV(Mode) ? SinceMandatory >= Period : (VentMode::HasMandatory(Mode) && BreathT >= Period))
				{
					StartBreath(false, false);
				}
			}
		}

		S.bInsp = bBreathInsp;
		S.bSpontaneous = bSpontBreath;
		S.bTriggered = bTriggeredBreath;

		if (!bCircuitConnected) // lung exchanges with atmosphere, the ventilator sees no pressure or flow
		{
			Volume_mL = FMath::Max(0.f, Volume_mL + (Pmus - Pel) / R * 1000.f * Dt);
			S.Volume_mL = Volume_mL;
			LastFlow = 0.f;
			return S;
		}

		float Flow;
		float PawDip = 0.f;
		if (bBreathInsp)
		{
			if (bSpontBreath)
			{
				Flow = FMath::Max(0.f, (Set.PressureSupport_cmH2O - Pel + Pmus) / R);
				PeakSpontFlow = FMath::Max(PeakSpontFlow, Flow);
			}
			else if (VentMode::IsVolume(Mode))
			{
				const float Vt = Set.TidalVolume_mL * (bSighBreath ? SighVolumeFactor : 1.f);
				Flow = (Vt / Set.EffectiveInspTime_s()) * 0.001f; // square flow, L/s
			}
			else
			{
				const float P = Set.InspPressure_cmH2O + (bSighBreath ? SighPressure_cmH2O : 0.f);
				Flow = FMath::Max(0.f, (P - Pel + Pmus) / R); // decelerating flow
			}
		}
		else
		{
			Flow = (Pmus - Pel) / R; // passive exhale to PEEP; an effort pulls flow back in
			PawDip = 0.25f * Pmus;    // the small dip that shows the patient's effort before the trigger
		}

		// A leak steals part of the inspiratory flow before it reaches the lung.
		const float LungFlow = (Flow > 0.f) ? Flow * (1.f - FMath::Clamp(Lung.LeakFraction, 0.f, 1.f)) : Flow;

		Volume_mL = FMath::Max(0.f, Volume_mL + LungFlow * 1000.f * Dt);
		S.Paw_cmH2O = bBreathInsp ? Set.PEEP_cmH2O + Pel + R * LungFlow - Pmus : Set.PEEP_cmH2O - PawDip;
		S.Flow_L_s = Flow;
		S.Volume_mL = Volume_mL;
		LastFlow = Flow;
		return S;
	}
};
