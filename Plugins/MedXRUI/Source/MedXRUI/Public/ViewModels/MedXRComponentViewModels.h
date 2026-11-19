#pragma once

#include "CoreMinimal.h"
#include "ViewModels/MedXRViewModel.h"
#include "MedXRComponentViewModels.generated.h"

/** VitalReadout states from the design system. */
UENUM(BlueprintType)
enum class EMedXRVitalState : uint8
{
	Normal,
	/** Dialled but not confirmed: amber ring and "SET?". */
	Changed,
	/** Teal check for about 2 s after Confirm. */
	Confirmed,
	/** Red ring, alert icon, red value. Stays until the cause clears. */
	Alarm,
};

/** Alarm priority, following the ventilator device convention. None hides the banner. */
UENUM(BlueprintType)
enum class EMedXRAlarmPriority : uint8
{
	None,
	/** Advisory: surface-200, cyan info icon, no sound. */
	Low,
	/** signal-amber fill, outline triangle, steady. */
	Medium,
	/** signal-red fill, filled triangle, 2 Hz pulse. Requires action. */
	High,
};

/** SnapTarget feedback states for an anatomy piece. */
UENUM(BlueprintType)
enum class EMedXRSnapState : uint8
{
	Ghost,
	Held,
	Near,
	Placed,
	Wrong,
};

/**
 * StepCard: progress, "Module · Step n of N", title, body and up to two actions.
 * Commands: the view calls Primary()/Secondary(); whoever drives the steps listens to OnPrimary/OnSecondary.
 */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRStepViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, ModuleName)
	MEDXR_VM_FIELD(int32, Step)
	MEDXR_VM_FIELD(int32, Total)
	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Body)
	MEDXR_VM_FIELD(FText, PrimaryLabel)
	MEDXR_VM_FIELD(FText, SecondaryLabel)
	MEDXR_VM_FIELD(bool, bPrimaryEnabled)
	MEDXR_VM_FIELD(bool, bShowProgress)

public:
	UFUNCTION(BlueprintCallable, Category = "MedXR|Step")
	void Primary() { OnPrimary.Broadcast(); }

	UFUNCTION(BlueprintCallable, Category = "MedXR|Step")
	void Secondary() { OnSecondary.Broadcast(); }

	FSimpleMulticastDelegate OnPrimary;
	FSimpleMulticastDelegate OnSecondary;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	FText ModuleName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	int32 Step = 1;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	int32 Total = 1;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	FText Title;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	FText Body;

	/** Empty hides the button. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	FText PrimaryLabel;

	/** Empty hides the button. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	FText SecondaryLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	bool bPrimaryEnabled = true;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Step", meta = (AllowPrivateAccess = "true"))
	bool bShowProgress = true;
};

/** VitalReadout: one ventilator parameter. Update at 2-4 Hz, not every frame. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRVitalViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Label)
	MEDXR_VM_FIELD(FText, Value)
	MEDXR_VM_FIELD(FText, Unit)
	MEDXR_VM_FIELD(FText, Setpoint)
	MEDXR_VM_FIELD(EMedXRVitalState, State)

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vital", meta = (AllowPrivateAccess = "true"))
	FText Label;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vital", meta = (AllowPrivateAccess = "true"))
	FText Value;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vital", meta = (AllowPrivateAccess = "true"))
	FText Unit;

	/** Empty hides the "set ..." line. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vital", meta = (AllowPrivateAccess = "true"))
	FText Setpoint;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vital", meta = (AllowPrivateAccess = "true"))
	EMedXRVitalState State = EMedXRVitalState::Normal;
};

/** AlarmBanner: one alarm at a time, highest priority. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRAlarmViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(EMedXRAlarmPriority, Priority)
	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Body)
	MEDXR_VM_FIELD(bool, bCanSilence)
	MEDXR_VM_FIELD(bool, bSilenced)

public:
	/** Silences the tone (it does not clear the alarm). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Alarm")
	void Silence() { OnSilence.Broadcast(); }

	FSimpleMulticastDelegate OnSilence;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Alarm", meta = (AllowPrivateAccess = "true"))
	EMedXRAlarmPriority Priority = EMedXRAlarmPriority::None;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Alarm", meta = (AllowPrivateAccess = "true"))
	FText Title;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Alarm", meta = (AllowPrivateAccess = "true"))
	FText Body;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Alarm", meta = (AllowPrivateAccess = "true"))
	bool bCanSilence = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Alarm", meta = (AllowPrivateAccess = "true"))
	bool bSilenced = false;
};

/** SnapTarget status for the piece in hand. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRSnapViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(EMedXRSnapState, State)
	MEDXR_VM_FIELD(FText, PartLabel)
	MEDXR_VM_FIELD(FText, Hint)
	MEDXR_VM_FIELD(bool, bVisible)

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Snap", meta = (AllowPrivateAccess = "true"))
	EMedXRSnapState State = EMedXRSnapState::Ghost;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Snap", meta = (AllowPrivateAccess = "true"))
	FText PartLabel;

	/** e.g. "3 cm from target". */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Snap", meta = (AllowPrivateAccess = "true"))
	FText Hint;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Snap", meta = (AllowPrivateAccess = "true"))
	bool bVisible = false;
};

/** A guide panel: a StepCard, optionally with a SnapTarget status under it. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRGuideViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

public:
	UMedXRGuideViewModel();

	UMedXRStepViewModel* GetStep() const { return Step; }
	UMedXRSnapViewModel* GetSnap() const { return Snap; }

	/** Hidden guides (Assess before the results) collapse the whole panel. */
	MEDXR_VM_FIELD(bool, bVisible)

protected:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Guide", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMedXRStepViewModel> Step;

	/** Null when the station has no snap feedback (ventilator). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Guide", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMedXRSnapViewModel> Snap;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Guide", meta = (AllowPrivateAccess = "true"))
	bool bVisible = true;
};
