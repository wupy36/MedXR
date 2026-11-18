#pragma once

#include "CoreMinimal.h"

/**
 * One Euro filter (Casiez et al. 2012): low jitter when slow, low lag when fast. Pure math, unit-tested.
 * Position units: cm and cm/s.
 */
struct FMedXROneEuroVec
{
	float MinCutoff = 1.0f;
	float Beta = 0.02f;
	float DCutoff = 1.0f;

	FVector X = FVector::ZeroVector;
	FVector DX = FVector::ZeroVector;
	bool bInit = false;

	static float Alpha(float Cutoff, float Dt)
	{
		const float Tau = 1.f / (2.f * PI * Cutoff);
		return 1.f / (1.f + Tau / Dt);
	}

	void Reset()
	{
		bInit = false;
		DX = FVector::ZeroVector;
	}

	FVector Filter(const FVector& In, float Dt)
	{
		if (!bInit)
		{
			X = In;
			bInit = true;
			return X;
		}
		if (Dt <= 0.f)
		{
			return X;
		}
		DX = FMath::Lerp(DX, (In - X) / Dt, Alpha(DCutoff, Dt));
		X  = FMath::Lerp(X, In, Alpha(MinCutoff + Beta * static_cast<float>(DX.Size()), Dt));
		return X;
	}
};

/** Rotation variant: cutoff driven by angular speed in deg/s, smoothing with Slerp. */
struct FMedXROneEuroQuat
{
	float MinCutoff = 1.0f;
	float Beta = 0.004f;
	float DCutoff = 1.0f;

	FQuat X = FQuat::Identity;
	float Speed = 0.f; // deg/s, filtered
	bool bInit = false;

	void Reset()
	{
		bInit = false;
		Speed = 0.f;
	}

	FQuat Filter(const FQuat& In, float Dt)
	{
		if (!bInit)
		{
			X = In;
			bInit = true;
			return X;
		}
		if (Dt <= 0.f)
		{
			return X;
		}
		const float RawSpeed = static_cast<float>(FMath::RadiansToDegrees(X.AngularDistance(In))) / Dt;
		Speed = FMath::Lerp(Speed, RawSpeed, FMedXROneEuroVec::Alpha(DCutoff, Dt));
		X = FQuat::Slerp(X, In, FMedXROneEuroVec::Alpha(MinCutoff + Beta * Speed, Dt)).GetNormalized();
		return X;
	}
};
