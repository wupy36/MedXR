#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Widgets/Components/MedXRWaveform.h"
#include "Widgets/MedXRView.h"
#include "VentG5Widgets.generated.h"

class SVentG5Graph;
class SVentDynamicLung;
class SVentStatusPanel;
class UBorder;
class UButton;
class USizeBox;
class UTextBlock;
class UVentScreenViewModel;

/**
 * Parts of the Hamilton G5-style ventilator screen (UVentScreen). Each view binds to one MedXRUI component viewmodel,
 * so it refreshes on that viewmodel's own field changes. G5 look: white numbers on the blue screen, light-blue labels.
 * Game thread only.
 */

/**
 * A monitored parameter: big value on the left, name and unit stacked on the right (the G5's main monitoring
 * parameters), or a smaller row for the secondary list. Viewmodel: UMedXRVitalViewModel (Label, Value, Unit, State).
 * Alarm: red cell. Values stay white otherwise (pending settings show on UVentG5Control).
 */
UCLASS(meta = (DisplayName = "Vent G5 Readout"))
class MEDXRVENTILATOR_API UVentG5Readout : public UMedXRView
{
	GENERATED_BODY()

public:
	/** Large (main parameter) or small (secondary list). Call after construction. */
	void SetLarge(bool bInLarge);

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	void ApplySize();

	bool bLarge = true;
	UPROPERTY(Transient) TObjectPtr<UBorder> Cell;
	UPROPERTY(Transient) TObjectPtr<USizeBox> ValueBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> UnitText;
};

/**
 * A touchable G5 control: value, name and unit inside a light-blue circle (settings) or rounded box (alarm limits,
 * patient data). Viewmodel: UMedXRVitalViewModel; a UVentItemViewModel adds selection and availability.
 * Changed (pending): amber fill until Confirm. Confirmed: green rim for a moment. Selected (being adjusted): white rim.
 * Not available in the mode being set up: faded and untouchable. Touching it broadcasts OnPressed with the item id.
 */
UCLASS(meta = (DisplayName = "Vent G5 Control"))
class MEDXRVENTILATOR_API UVentG5Control : public UMedXRView
{
	GENERATED_BODY()

public:
	static constexpr float DiameterPx = 84.f;

	/** Round (W x W) or a rounded box W x H. Call after construction. */
	void SetShape(bool bInRound, float InW = DiameterPx, float InH = DiameterPx);

	/** Touched: the bound UVentItemViewModel's ItemId (VentItem::None without one). */
	TMulticastDelegate<void(int32)> OnPressed;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UFUNCTION() void HandleClicked();
	void ApplyShape();
	float Radius() const { return bRound ? W * 0.5f : 8.f; }

	bool bRound = true;
	float W = DiameterPx;
	float H = DiameterPx;
	UPROPERTY(Transient) TObjectPtr<USizeBox> SizeBox;
	UPROPERTY(Transient) TObjectPtr<UBorder> Disc;
	UPROPERTY(Transient) TObjectPtr<UButton> Button;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> UnitText;
};

/**
 * A G5 text button (tabs, mode buttons, keypad keys, window options): light blue, dark blue when Active (the open
 * window, the running mode), amber when Pending (a mode waiting for Confirm). Broadcasts OnPressed with its Id.
 * No viewmodel; the owner sets the label and looks.
 */
UCLASS(meta = (DisplayName = "Vent G5 Button"))
class MEDXRVENTILATOR_API UVentG5Button : public UMedXRView
{
	GENERATED_BODY()

public:
	/** Id broadcast on press, label, size in px (<= 0 leaves an axis free) and font size. */
	void Setup(int32 InId, const FText& InLabel, float InW, float InH, float InFontPx = 15.f);
	void SetLabel(const FText& InLabel);
	void SetActive(bool bInActive);
	void SetPending(bool bInPending);
	void SetButtonEnabled(bool bInEnabled);
	int32 GetId() const { return Id; }

	TMulticastDelegate<void(int32)> OnPressed;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;

private:
	UFUNCTION() void HandleClicked();
	void ApplyLook();

	int32 Id = INDEX_NONE;
	float FontPx = 15.f;
	bool bActive = false;
	bool bPending = false;
	UPROPERTY(Transient) TObjectPtr<USizeBox> SizeBox;
	UPROPERTY(Transient) TObjectPtr<UButton> Button;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelText;
};

/**
 * The alarm message bar across the top of the screen. Viewmodel: UMedXRAlarmViewModel. High priority: red; medium
 * and low: yellow with dark text; an advisory with no priority (Standby): blue; nothing to say: empty well.
 * Its Silence button calls the alarm viewmodel's Silence command.
 */
UCLASS(meta = (DisplayName = "Vent G5 Alarm Bar"))
class MEDXRVENTILATOR_API UVentG5AlarmBar : public UMedXRView
{
	GENERATED_BODY()

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UFUNCTION() void HandleSilence();

	UPROPERTY(Transient) TObjectPtr<UBorder> Bar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(Transient) TObjectPtr<UButton> SilenceButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SilenceText;
};

/**
 * A G5 waveform panel: dark well, grid, the channel name and unit at top left, the scale at the left edge and a
 * coloured trace (Paw yellow, Flow pink, Volume green). Repaints every frame while visible. Data from any
 * IMedXRWaveformSource; with none, draws only the grid.
 */
UCLASS(meta = (DisplayName = "Vent G5 Graph"))
class MEDXRVENTILATOR_API UVentG5Graph : public UWidget
{
	GENERATED_BODY()

public:
	void SetSource(UObject* InSource);
	void SetChannel(EMedXRWaveChannel InChannel);

	/** 0: the waveform of the channel; 1: a pressure-volume loop; 2: a flow-volume loop (loops need a UVentScreenViewModel source). */
	void SetLoop(int32 InLoop) { Loop = InLoop; }
	int32 GetLoop() const { return Loop; }
	UObject* GetSourceObject() const { return Source.Get(); }

	EMedXRWaveChannel GetChannel() const { return Channel; }
	const IMedXRWaveformSource* GetSource() const { return Cast<IMedXRWaveformSource>(Source.Get()); }

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	EMedXRWaveChannel Channel = EMedXRWaveChannel::Pressure;
	int32 Loop = 0;
	TWeakObjectPtr<UObject> Source;
	TSharedPtr<SVentG5Graph> MyGraph;
};

/**
 * The Dynamic Lung: trachea, bronchial tree and two lungs that fill with every breath. Lung size follows compliance
 * (stiff lungs are smaller), the airways turn amber then red as resistance rises, and a disconnected circuit leaves
 * the lungs collapsed and grey. Reads UVentScreenViewModel::GetDynamicLung every paint; with no viewmodel (editor
 * preview) draws a resting lung.
 */
UCLASS(meta = (DisplayName = "Vent Dynamic Lung"))
class MEDXRVENTILATOR_API UVentDynamicLung : public UWidget
{
	GENERATED_BODY()

public:
	void SetScreenViewModel(UVentScreenViewModel* InViewModel);
	const UVentScreenViewModel* GetScreenViewModel() const { return ViewModel.Get(); }

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TWeakObjectPtr<UVentScreenViewModel> ViewModel;
	TSharedPtr<SVentDynamicLung> MyLung;
};

/**
 * The Vent Status panel (G5-style): six columns in three groups (oxygenation, CO2 elimination, patient activity), each
 * with its weaning zone in green and the current value as a marker. The frame turns green with a timer while every value
 * is in its zone. Reads UVentScreenViewModel::GetVentStatus every paint.
 */
UCLASS(meta = (DisplayName = "Vent Status Panel"))
class MEDXRVENTILATOR_API UVentStatusPanel : public UWidget
{
	GENERATED_BODY()

public:
	void SetScreenViewModel(UVentScreenViewModel* InViewModel) { ViewModel = InViewModel; }
	const UVentScreenViewModel* GetScreenViewModel() const { return ViewModel.Get(); }

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TWeakObjectPtr<UVentScreenViewModel> ViewModel;
	TSharedPtr<SVentStatusPanel> MyPanel;
};
