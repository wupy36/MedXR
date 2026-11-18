#pragma once

#include "CoreMinimal.h"

/**
 * Snap evaluation in assembly-local space. Pure math: no UObject, no rendering, unit-tested.
 * Errors are measured in the assembly root's local frame so millimetre tolerances stay true after the
 * user scales the whole model (1 UU = 1 cm).
 */
struct FMedXRSnapResult
{
	float PosErrMm = 0.f;
	float RotErrDeg = 0.f;
	bool bWithinTolerance = false;
};

namespace MedXRSnapMath
{
	inline FMedXRSnapResult Evaluate(const FTransform& PartWorld, const FTransform& AssemblyRootWorld, const FTransform& TargetRelative,
	                                 float PosToleranceMm, float RotToleranceDeg)
	{
		const FTransform PartLocal = PartWorld.GetRelativeTransform(AssemblyRootWorld);

		FMedXRSnapResult R;
		R.PosErrMm  = static_cast<float>(FVector::Dist(PartLocal.GetLocation(), TargetRelative.GetLocation()) * 10.0); // UU = cm
		R.RotErrDeg = static_cast<float>(FMath::RadiansToDegrees(PartLocal.GetRotation().AngularDistance(TargetRelative.GetRotation())));
		R.bWithinTolerance = R.PosErrMm <= PosToleranceMm && R.RotErrDeg <= RotToleranceDeg;
		return R;
	}
}
