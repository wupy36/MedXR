#include "Input/MedXRHandTrackingInputSource.h"

#include "HeadMountedDisplayFunctionLibrary.h"
#include "HeadMountedDisplayTypes.h"
#include "Input/MedXRHandState.h"

FMedXRHandTrackingInputSource::FMedXRHandTrackingInputSource(UObject* InWorldContext)
	: WorldContext(InWorldContext)
{
}

bool FMedXRHandTrackingInputSource::Poll(EControllerHand Hand, FMedXRHandState& Out) const
{
	Out.bTracked = false;
	// No XR session (desktop PIE with an OpenXR runtime installed): querying the runtime logs every frame.
	if (!UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		return false;
	}
	UObject* Ctx = WorldContext.Get();
	if (!Ctx)
	{
		return false;
	}

	FXRHandTrackingState S;
	UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(Ctx, EXRSpaceType::UnrealWorldSpace, Hand, S);
	if (!S.bValid || S.TrackingStatus == ETrackingStatus::NotTracked
		|| S.HandKeyLocations.Num() < EHandKeypointCount || S.HandKeyRotations.Num() < EHandKeypointCount)
	{
		return false;
	}

	const FVector Thumb  = S.HandKeyLocations[(int32)EHandKeypoint::ThumbTip];
	const FVector Index  = S.HandKeyLocations[(int32)EHandKeypoint::IndexTip];
	const FVector Middle = S.HandKeyLocations[(int32)EHandKeypoint::MiddleTip];
	const FVector Palm   = S.HandKeyLocations[(int32)EHandKeypoint::Palm];

	const float PinchCm = static_cast<float>(FVector::Dist(Thumb, Index));
	const float CurlCm  = static_cast<float>(FVector::Dist(Middle, Palm));

	Out.Select  = 1.f - FMath::Clamp((PinchCm - PinchClosedCm) / FMath::Max(PinchOpenCm - PinchClosedCm, KINDA_SMALL_NUMBER), 0.f, 1.f);
	Out.Grip    = 1.f - FMath::Clamp((CurlCm - 3.f) / 5.f, 0.f, 1.f); // ~3 cm fist, ~8 cm open hand
	Out.Pose    = FTransform(S.HandKeyRotations[(int32)EHandKeypoint::Palm], (Thumb + Index) * 0.5);
	Out.PokeTip = Index;
	Out.bTracked = true;
	return true;
}
