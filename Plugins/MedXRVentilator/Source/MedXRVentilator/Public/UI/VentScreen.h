#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "VentScreen.generated.h"

class UMedXRAlarmBanner;
class UMedXRButton;
class UMedXRStepCard;
class UMedXRText;
class UMedXRVitalReadout;
class UMedXRWaveform;
class USizeBox;

/**
 * The ventilator screen (1040 px panel): title and status row, alarm banner, pressure and flow waveforms
 * (same width, pressure on top), a full-width 2 x 3 grid of equal vitals tiles (Ppeak, PEEP, VT / RR, MV, Pinsp), then
 * Cancel and Confirm. The banner's space is reserved, so the screen keeps its size when alarms come and go.
 * Built entirely from MedXRUI components; this widget only lays them out and hands each its sub-viewmodel.
 *
 * Viewmodel: UVentScreenViewModel. Cancel/Confirm call its commands and are enabled only while settings are pending.
 * Threading: game thread only.
 */
UCLASS(meta = (DisplayName = "Vent Screen"))
class MEDXRVENTILATOR_API UVentScreen : public UMedXRView
{
	GENERATED_BODY()

public:
	static constexpr float WidthPx = 1040.f;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandleConfirm();
	void HandleCancel();
	/** Raises the banner slot to the tallest banner measured so far. */
	void ReserveHeights();

	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> StatusText;
	UPROPERTY(Transient) TObjectPtr<UMedXRAlarmBanner> Banner;
	/** Holds the banner's space while it is collapsed, so the screen keeps its size when an alarm appears. */
	UPROPERTY(Transient) TObjectPtr<USizeBox> BannerSlot;
	UPROPERTY(Transient) TObjectPtr<UMedXRWaveform> PressureWave;
	UPROPERTY(Transient) TObjectPtr<UMedXRWaveform> FlowWave;
	UPROPERTY(Transient) TArray<TObjectPtr<UMedXRVitalReadout>> Vitals;
	/** One per vital: fixed-width (320 px) tile. */
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> VitalSlots;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> CancelButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> ConfirmButton;
};

/**
 * The guide panel beside the ventilator: a StepCard bound to the guide's Step viewmodel. Collapses while the guide is
 * hidden (Assess, until the results).
 *
 * Viewmodel: UMedXRGuideViewModel (UVentGuideViewModel).
 */
UCLASS(meta = (DisplayName = "Vent Guide Panel"))
class MEDXRVENTILATOR_API UVentGuidePanel : public UMedXRView
{
	GENERATED_BODY()

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UPROPERTY(Transient) TObjectPtr<UMedXRStepCard> Card;
};
