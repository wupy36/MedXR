#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "VentScreen.generated.h"

class UBorder;
class UButton;
class UMedXRStepCard;
class UTextBlock;
class UVentDynamicLung;
class UVentG5AlarmBar;
class UVentG5Button;
class UVentG5Control;
class UVentG5Graph;
class UVentG5Readout;
class UVentScreenViewModel;
class UVentStatusPanel;
class UWidgetSwitcher;

/**
 * The ventilator screen, laid out like a Hamilton G5 (fixed WidthPx x HeightPx, fitted to the housing's display):
 *  - top: the alarm message bar (with Silence), the Patient / Additions / Modes tabs and the active mode box;
 *  - left: the main monitoring parameters (Ppeak, ExpMinVol, VTE, fTotal, I:E) over a secondary list
 *    (PEEP/CPAP, Pmean, Oxygen, fSpont);
 *  - centre: Paw and Flow waveforms, then the Dynamic Lung or Vent Status beside the Volume waveform or a loop;
 *  - right: four touchable round controls for the mode being set up, Controls / Alarms, then Cancel and Confirm;
 *  - bottom: the Monitoring / Graphics / Tools / Events / System tabs and the ventilation status.
 * Every tab opens its window over the left and centre areas (touch it again, or X, to close). Touching a control or an
 * alarm limit opens the adjust panel beside the controls: - / +, a keypad, and the hardware knob (AVentilatorActor).
 * G5-style, not Hamilton artwork.
 *
 * Viewmodel: UVentScreenViewModel. Without one (editor preview) it shows a viewmodel with no controller: labels and dashes.
 * Cancel/Confirm call its commands and are enabled only while settings are pending.
 * Threading: game thread only.
 */
UCLASS(meta = (DisplayName = "Vent Screen"))
class MEDXRVENTILATOR_API UVentScreen : public UMedXRView
{
	GENERATED_BODY()

public:
	static constexpr float WidthPx = 1120.f;
	static constexpr float HeightPx = 680.f;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UFUNCTION() void HandleConfirm();
	UFUNCTION() void HandleCancel();
	void HandleItemPressed(int32 ItemId);
	void HandleWindowButton(int32 Window);
	void HandleModeButton(int32 Mode);
	void HandleAdjustButton(int32 Key);
	void HandleGraphicsButton(int32 Choice);
	void HandleToolButton(int32 Tool);
	void HandlePatientButton(int32 Choice);

	void BuildWindows(UWidgetTree& Tree);
	void BuildAdjustPanel(UWidgetTree& Tree);
	UVentG5Button* MakeButton(UWidgetTree& Tree, const FString& Name, int32 Id, const FText& Label, float W, float H, float FontPx,
		void (UVentScreen::*Handler)(int32));
	UVentG5Control* MakeControl(UWidgetTree& Tree, const FString& Name, bool bRound, float W, float H);

	/** The viewmodel shown: the bound one, else the preview. */
	UVentScreenViewModel* ShownViewModel() const;

	UPROPERTY(Transient) TObjectPtr<UVentScreenViewModel> PreviewViewModel;

	UPROPERTY(Transient) TObjectPtr<UVentG5AlarmBar> AlarmBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PatientText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Readout>> MainReadouts;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Readout>> SecondaryReadouts;
	UPROPERTY(Transient) TObjectPtr<UVentG5Readout> ComplianceReadout;
	UPROPERTY(Transient) TObjectPtr<UVentG5Readout> ResistanceReadout;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Control>> Controls;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Graph>> Graphs;
	UPROPERTY(Transient) TObjectPtr<UVentG5Graph> LowerGraph;
	UPROPERTY(Transient) TObjectPtr<UVentDynamicLung> Lung;
	UPROPERTY(Transient) TObjectPtr<UVentStatusPanel> VentStatus;
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> LowerLeftSwitcher;
	UPROPERTY(Transient) TObjectPtr<UButton> CancelButton;
	UPROPERTY(Transient) TObjectPtr<UButton> ConfirmButton;

	// Windows.
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Button>> WindowTabs;
	UPROPERTY(Transient) TObjectPtr<UBorder> WindowPanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WindowTitle;
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> WindowSwitcher;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Button>> ModeButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Button>> GraphicsButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Button>> PatientButtons;
	UPROPERTY(Transient) TObjectPtr<UVentG5Button> O2Button;
	UPROPERTY(Transient) TObjectPtr<UVentG5Button> ManualBreathButton;
	UPROPERTY(Transient) TObjectPtr<UVentG5Button> SighButton;
	/** Controls window (every setting), Alarms window (every limit), Patient window (height), by VentItem id. */
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Control>> ItemControls;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Readout>> MonitoringReadouts;
	UPROPERTY(Transient) TArray<TObjectPtr<UVentG5Readout>> AlarmCurrentReadouts;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModeInfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ControlsHintText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EventsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SystemText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToolsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PatientInfoText;

	// Adjust panel.
	UPROPERTY(Transient) TObjectPtr<UBorder> AdjustPanel;
	UPROPERTY(Transient) TObjectPtr<UBorder> SelValueBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelLabelText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelUnitText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelRangeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelHintText;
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
