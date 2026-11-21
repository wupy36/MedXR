#include "Input/MedXRControllerInputSource.h"

#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Input/MedXRHandState.h"
#include "InputAction.h"

namespace MedXRControllerKeys
{
	// Raw-key fallback used only until the Enhanced Input assets exist. Covers the common OpenXR interaction profiles.
	static const FKey SelectLeft[]  = { EKeys::OculusTouch_Left_Trigger_Axis,  EKeys::ValveIndex_Left_Trigger_Axis };
	static const FKey SelectRight[] = { EKeys::OculusTouch_Right_Trigger_Axis, EKeys::ValveIndex_Right_Trigger_Axis };
	static const FKey GripLeft[]    = { EKeys::OculusTouch_Left_Grip_Axis,     EKeys::ValveIndex_Left_Grip_Axis };
	static const FKey GripRight[]   = { EKeys::OculusTouch_Right_Grip_Axis,    EKeys::ValveIndex_Right_Grip_Axis };
}

FMedXRControllerInputSource::FMedXRControllerInputSource(APlayerController* InPlayerController, const FMedXRControllerBindings& InBindings)
	: PlayerController(InPlayerController)
	, Bindings(InBindings)
{
}

float FMedXRControllerInputSource::ReadAxis(const TWeakObjectPtr<const UInputAction>& Action, TConstArrayView<FKey> FallbackKeys) const
{
	APlayerController* PC = PlayerController.Get();
	if (!PC)
	{
		return 0.f;
	}

	if (const UInputAction* IA = Action.Get())
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (const UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (const UEnhancedPlayerInput* PlayerInput = Subsystem->GetPlayerInput())
				{
					return PlayerInput->GetActionValue(IA).Get<float>();
				}
			}
		}
	}

	float Value = 0.f;
	for (const FKey& Key : FallbackKeys)
	{
		Value = FMath::Max(Value, PC->GetInputAnalogKeyState(Key));
	}
	return Value;
}

bool FMedXRControllerInputSource::Poll(EControllerHand Hand, FMedXRHandState& Out) const
{
	APlayerController* PC = PlayerController.Get();
	Out.bTracked = false;
	if (!PC || !UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		return false;
	}

	FXRMotionControllerState Grip;
	UHeadMountedDisplayFunctionLibrary::GetMotionControllerState(PC, EXRSpaceType::UnrealWorldSpace, Hand, EXRControllerPoseType::Grip, Grip);
	if (!Grip.bValid || Grip.TrackingStatus == ETrackingStatus::NotTracked)
	{
		return false;
	}

	FXRMotionControllerState Aim;
	UHeadMountedDisplayFunctionLibrary::GetMotionControllerState(PC, EXRSpaceType::UnrealWorldSpace, Hand, EXRControllerPoseType::Aim, Aim);

	const bool bLeft = Hand == EControllerHand::Left;
	using namespace MedXRControllerKeys;

	Out.Pose = FTransform(Grip.ControllerRotation, Grip.ControllerLocation);
	Out.PokeTip = Aim.bValid
		? Aim.ControllerLocation + Aim.ControllerRotation.GetForwardVector() * 4.0  // ~4 cm ahead of the aim origin
		: Grip.ControllerLocation + Grip.ControllerRotation.GetForwardVector() * 8.0;
	Out.Select = bLeft ? ReadAxis(Bindings.SelectLeft, SelectLeft) : ReadAxis(Bindings.SelectRight, SelectRight);
	Out.Grip   = bLeft ? ReadAxis(Bindings.GripLeft, GripLeft)     : ReadAxis(Bindings.GripRight, GripRight);
	Out.bTracked = true;
	return true;
}
