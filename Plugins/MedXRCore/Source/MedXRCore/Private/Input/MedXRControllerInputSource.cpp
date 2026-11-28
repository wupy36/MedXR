#include "Input/MedXRControllerInputSource.h"

#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Input/MedXRHandState.h"
#include "InputAction.h"
#include "MedXRCore.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Misc/CoreDelegates.h"

namespace MedXRControllerKeys
{
	// Raw keys read alongside the Enhanced Input actions (player input and Slate key watcher). Covers the common OpenXR profiles.
	static const FKey SelectLeft[]  = { EKeys::OculusTouch_Left_Trigger_Axis,  EKeys::OculusTouch_Left_Trigger_Click,  EKeys::ValveIndex_Left_Trigger_Axis };
	static const FKey SelectRight[] = { EKeys::OculusTouch_Right_Trigger_Axis, EKeys::OculusTouch_Right_Trigger_Click, EKeys::ValveIndex_Right_Trigger_Axis };
	static const FKey GripLeft[]    = { EKeys::OculusTouch_Left_Grip_Axis,     EKeys::ValveIndex_Left_Grip_Axis };
	static const FKey GripRight[]   = { EKeys::OculusTouch_Right_Grip_Axis,    EKeys::ValveIndex_Right_Grip_Axis };
}

/**
 * Records XR controller key values as Slate sees them, before any routing. Never consumes an event.
 * OpenXR sends controller buttons as gamepad-style key/analog events to the focused widget path; when a widget
 * component's button holds focus they never reach the viewport or the player controller.
 */
class FMedXRXRKeyWatcher final : public IInputProcessor
{
public:
	float Get(const FKey& Key) const
	{
		const float* Found = Values.Find(Key);
		return Found ? *Found : 0.f;
	}

	/** Forget all values: Meta sends no release when an action goes inactive (system menu, focus loss). */
	void Clear() { Values.Reset(); }

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Record(InKeyEvent.GetKey(), 1.f);
		return false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Record(InKeyEvent.GetKey(), 0.f);
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		Record(InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetAnalogValue());
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("MedXRXRKeyWatcher"); }

private:
	void Record(const FKey& Key, float Value)
	{
		if (Key.IsMouseButton())
		{
			return;
		}
		Values.Add(Key, Value);
		// First sighting of each pressed key, for on-device diagnosis.
		if (Value > 0.5f && !Seen.Contains(Key) && Seen.Num() < 32)
		{
			Seen.Add(Key);
			UE_LOG(LogMedXRCore, Log, TEXT("XR key seen by Slate: %s (%.2f)"), *Key.ToString(), Value);
		}
	}

	TMap<FKey, float> Values;
	TSet<FKey> Seen;
};

FMedXRControllerInputSource::FMedXRControllerInputSource(APlayerController* InPlayerController, const FMedXRControllerBindings& InBindings)
	: PlayerController(InPlayerController)
	, Bindings(InBindings)
{
	if (FSlateApplication::IsInitialized())
	{
		KeyWatcher = MakeShared<FMedXRXRKeyWatcher>();
		FSlateApplication::Get().RegisterInputPreProcessor(KeyWatcher, 0);
		TWeakPtr<FMedXRXRKeyWatcher> Weak = KeyWatcher;
		auto ClearWatcher = [Weak]() { if (TSharedPtr<FMedXRXRKeyWatcher> W = Weak.Pin()) { W->Clear(); } };
		DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddLambda(ClearWatcher);
		HeadsetRemovedHandle = FCoreDelegates::VRHeadsetRemovedFromHead.AddLambda(ClearWatcher);
	}
}

FMedXRControllerInputSource::~FMedXRControllerInputSource()
{
	FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
	FCoreDelegates::VRHeadsetRemovedFromHead.Remove(HeadsetRemovedHandle);
	if (KeyWatcher.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(KeyWatcher);
	}
}

float FMedXRControllerInputSource::ReadAxis(const TWeakObjectPtr<const UInputAction>& Action, TConstArrayView<FKey> FallbackKeys) const
{
	APlayerController* PC = PlayerController.Get();
	if (!PC)
	{
		return 0.f;
	}

	float Value = 0.f;
	if (const UInputAction* IA = Action.Get())
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (const UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (const UEnhancedPlayerInput* PlayerInput = Subsystem->GetPlayerInput())
				{
					Value = PlayerInput->GetActionValue(IA).Get<float>();
				}
			}
		}
	}

	// Raw key state as well: if the action set did not bind on this runtime, the keys may still arrive.
	for (const FKey& Key : FallbackKeys)
	{
		Value = FMath::Max(Value, Key.IsAnalog() ? PC->GetInputAnalogKeyState(Key) : (PC->IsInputKeyDown(Key) ? 1.f : 0.f));
		if (KeyWatcher.IsValid())
		{
			Value = FMath::Max(Value, KeyWatcher->Get(Key));
		}
	}
	return Value;
}

float FMedXRControllerInputSource::ReadSigned(const FKey& Key) const
{
	// Signed axis (thumbstick): the watcher keeps the sign; player input as a fallback. Largest magnitude wins.
	const APlayerController* PC = PlayerController.Get();
	const float FromPC = PC ? PC->GetInputAnalogKeyState(Key) : 0.f;
	const float FromWatcher = KeyWatcher.IsValid() ? KeyWatcher->Get(Key) : 0.f;
	return FMath::Abs(FromWatcher) > FMath::Abs(FromPC) ? FromWatcher : FromPC;
}

float FMedXRControllerInputSource::ReadMenu() const
{
	static const FKey Keys[] = { EKeys::OculusTouch_Left_X_Click, EKeys::OculusTouch_Left_Y_Click };
	return ReadAxis(Bindings.Menu, Keys);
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
	Out.bHasAim = Aim.bValid;
	if (Aim.bValid)
	{
		Out.AimPose = FTransform(Aim.ControllerRotation, Aim.ControllerLocation);
	}
	Out.PokeTip = Aim.bValid
		? Aim.ControllerLocation + Aim.ControllerRotation.GetForwardVector() * 4.0  // ~4 cm ahead of the aim origin
		: Grip.ControllerLocation + Grip.ControllerRotation.GetForwardVector() * 8.0;
	Out.Select = bLeft ? ReadAxis(Bindings.SelectLeft, SelectLeft) : ReadAxis(Bindings.SelectRight, SelectRight);
	Out.Grip   = bLeft ? ReadAxis(Bindings.GripLeft, GripLeft)     : ReadAxis(Bindings.GripRight, GripRight);
	Out.ThumbstickY = ReadSigned(bLeft ? EKeys::OculusTouch_Left_Thumbstick_Y : EKeys::OculusTouch_Right_Thumbstick_Y);
	Out.ThumbstickX = ReadSigned(bLeft ? EKeys::OculusTouch_Left_Thumbstick_X : EKeys::OculusTouch_Right_Thumbstick_X);
	Out.bTracked = true;
	return true;
}
