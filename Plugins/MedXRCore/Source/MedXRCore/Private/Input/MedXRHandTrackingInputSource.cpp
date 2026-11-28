#include "Input/MedXRHandTrackingInputSource.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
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

	// Hand ray: shoulder -> index knuckle, smoothed. Needs the head pose from the camera manager.
	Out.bHasAim = false;
	const APlayerController* PC = Cast<APlayerController>(Ctx);
	if (PC && PC->PlayerCameraManager)
	{
		const FVector Head = PC->PlayerCameraManager->GetCameraLocation();
		const FRotator HeadYaw(0.0, PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.0);
		const float Side = Hand == EControllerHand::Left ? -1.f : 1.f;
		const FVector Shoulder = Head - FVector::UpVector * ShoulderDropCm + HeadYaw.RotateVector(FVector::RightVector) * (ShoulderWidthCm * Side);
		const FVector Knuckle = S.HandKeyLocations[(int32)EHandKeypoint::IndexProximal];
		const FVector Dir = (Knuckle - Shoulder).GetSafeNormal();
		if (!Dir.IsNearlyZero())
		{
			FVector& Smoothed = AimDir[Hand == EControllerHand::Left ? 0 : 1];
			Smoothed = Smoothed.IsNearlyZero() ? Dir : FMath::Lerp(Smoothed, Dir, AimSmoothing).GetSafeNormal();
			Out.AimPose = FTransform(Smoothed.Rotation(), Knuckle);
			Out.bHasAim = true;
		}
	}
	Out.bTracked = true;
	return true;
}
