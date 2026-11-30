#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "ViewModels/MedXRViewModel.h"
#include "VentilatorController.h"
#include "Widgets/Components/MedXRWaveform.h"
#include "VentScreenViewModel.generated.h"

/** What the Dynamic Lung draws, read every paint. Factors are relative to a normal adult lung (C 50 mL/cmH2O, R 10 cmH2O/L/s). */
struct FVentDynamicLungState
{
	/** Powered and connected to a controller: draw the lung in colour. */
	bool bActive = false;
	/** Breaths are being delivered (the lung moves). */
	bool bVentilating = false;
	bool bDisconnected = false;
	/** The breath in progress is a spontaneous (patient-triggered, supported) one. */
	bool bSpontaneous = false;
	/** Lung volume above end-expiratory level, as a fraction of 500 mL. */
	float VolumeFraction = 0.f;
	float ComplianceFactor = 1.f;
	float ResistanceFactor = 1.f;
};

/** One column of the Vent Status panel: a value on a scale with its weaning zone. */
struct FVentStatusIndicator
{
	FText Label;
	FText Value;
	FText Unit;
	/** Where the value sits on the column, 0 (bottom) .. 1 (top). */
	float Fraction = 0.f;
	/** The weaning zone on the same scale. */
	float ZoneLow = 0.f;
	float ZoneHigh = 1.f;
	bool bValid = false;
	bool bInZone = false;
};

/** The G5-style Vent Status panel: oxygenation, CO2 elimination and patient activity, each against a weaning zone. */
struct FVentStatusState
{
	static constexpr int32 Count = 6;
	FVentStatusIndicator Indicators[Count];
	/** Group titles over pairs of columns. */
	FText Groups[3];
	bool bActive = false;
	bool bAllInZone = false;
	float InZoneSeconds = 0.f;
};

/** The screen's windows, opened from the top and bottom tabs and the Controls / Alarms buttons. */
UENUM(BlueprintType)
enum class EVentWindow : uint8
{
	None,
	Patient,
	Additions,
	Modes,
	Controls,
	Alarms,
	Monitoring,
	Graphics,
	Tools,
	Events,
	System,
};

/** What the lower-left panel shows (Graphics window). */
UENUM(BlueprintType)
enum class EVentLowerLeft : uint8
{
	DynamicLung,
	VentStatus,
};

/** What the lower-right graph shows (Graphics window). */
UENUM(BlueprintType)
enum class EVentLowerRight : uint8
{
	Volume,
	PVLoop,
	FVLoop,
};

/**
 * Adjustable item ids: the settings (EVentSetting order), then the alarm limits (EVentAlarmLimit order), then the
 * patient's height. An item is touched on the screen, then changed with the knob, the + / - buttons or the keypad.
 */
namespace VentItem
{
	constexpr int32 None = INDEX_NONE;
	constexpr int32 FirstLimit = static_cast<int32>(EVentSetting::Count);
	constexpr int32 Height = FirstLimit + static_cast<int32>(EVentAlarmLimit::Count);
	constexpr int32 Count = Height + 1;
	inline int32 FromSetting(EVentSetting S)  { return static_cast<int32>(S); }
	inline int32 FromLimit(EVentAlarmLimit L) { return FirstLimit + static_cast<int32>(L); }
	inline bool IsSetting(int32 Id)           { return Id >= 0 && Id < FirstLimit; }
	inline bool IsLimit(int32 Id)             { return Id >= FirstLimit && Id < Height; }
}

/** Keypad keys: 0-9 are the digits. */
namespace VentKey
{
	constexpr int32 Dot = 10;
	constexpr int32 Back = 11;
	constexpr int32 Clear = 12;
	constexpr int32 Enter = 13;
}

/**
 * A touchable control (setting, alarm limit or patient height): the vital fields (name, value, unit, state) plus which
 * item it is, whether it is the one being adjusted, and whether it applies in the mode being set up.
 */
UCLASS(BlueprintType)
class MEDXRVENTILATOR_API UVentItemViewModel : public UMedXRVitalViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(bool, bSelected)
	MEDXR_VM_FIELD(bool, bAvailable)

public:
	int32 ItemId = VentItem::None;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true"))
	bool bSelected = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true"))
	bool bAvailable = true;
};

/**
 * The ventilator screen's viewmodel (Hamilton G5-style): mode and status, the alarm bar, main and secondary
 * monitoring parameters, the touchable controls and alarm limits with their adjust panel (knob, + / -, keypad), the
 * windows (Patient, Additions, Modes, Controls, Alarms, Monitoring, Graphics, Tools, Events, System), the Paw / Flow /
 * Volume waveforms and loops, the Dynamic Lung and Vent Status, and Confirm / Cancel for pending settings.
 * The six original vitals (GetVitals) are kept; four of them double as G5 main parameters.
 *
 * Model: one UVentilatorController (SetController). Reacts to OnPendingChanged, OnSilenceChanged, OnAlarmsChanged and
 * OnStateChanged; polls at RefreshHz for the per-breath numbers, the silence countdown and the "Confirmed" fade.
 * The graphs pull samples straight from the controller's ring buffer (GetWaveformData, GetLoopData).
 *
 * Owns: its sub-viewmodels, the screen's UI state (open window, selected item, keypad entry, graph choices, patient
 * height) and a core-ticker registration.
 * Must not: reference widgets; change settings except through the controller's Adjust / Confirm / Cancel paths.
 * Threading: game thread only.
 */
UCLASS(BlueprintType)
class MEDXRVENTILATOR_API UVentScreenViewModel : public UMedXRViewModel, public IMedXRWaveformSource
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Status)
	MEDXR_VM_FIELD(bool, bHasPending)
	MEDXR_VM_FIELD(FText, ModeName)
	MEDXR_VM_FIELD(FText, PatientGroup)
	MEDXR_VM_FIELD(bool, bModePending)
	MEDXR_VM_FIELD(bool, bVentilating)
	MEDXR_VM_FIELD(EVentWindow, OpenWindow)
	MEDXR_VM_FIELD(int32, SelectedItem)
	MEDXR_VM_FIELD(FText, SelLabel)
	MEDXR_VM_FIELD(FText, SelValue)
	MEDXR_VM_FIELD(FText, SelUnit)
	MEDXR_VM_FIELD(FText, SelRange)
	MEDXR_VM_FIELD(FText, SelHint)
	MEDXR_VM_FIELD(bool, bSelPending)
	MEDXR_VM_FIELD(bool, bEntering)
	MEDXR_VM_FIELD(EVentLowerLeft, LowerLeft)
	MEDXR_VM_FIELD(EVentLowerRight, LowerRight)
	MEDXR_VM_FIELD(int32, ActiveMode)
	MEDXR_VM_FIELD(int32, PendingMode)
	MEDXR_VM_FIELD(FText, ModeInfo)
	MEDXR_VM_FIELD(FText, EventsText)
	MEDXR_VM_FIELD(FText, SystemText)
	MEDXR_VM_FIELD(FText, ToolsText)
	MEDXR_VM_FIELD(FText, PatientInfo)
	MEDXR_VM_FIELD(bool, bSighOn)
	MEDXR_VM_FIELD(bool, bO2Enrichment)
	MEDXR_VM_FIELD(bool, bFemale)
	MEDXR_VM_FIELD(int32, PatientEffortLevel)

public:
	UVentScreenViewModel();

	/** How long a vital shows "Confirmed" after Confirm. */
	static constexpr float ConfirmedSeconds = 2.f;

	/** Silence duration for the banner's Silence button (the design system: 2 min). */
	static constexpr float SilenceSeconds = 120.f;

	/** Vitals update rate (design system: 2-4 Hz). */
	static constexpr float RefreshHz = 4.f;

	/** Most keypad characters an entry takes. */
	static constexpr int32 MaxEntryChars = 6;

	/** Patient breathing presets for the Patient window (instructor): none, weak, normal, distressed. */
	static constexpr int32 EffortLevels = 4;

	/** Binds to a controller (unbinding the previous one) and refreshes. Null clears. Starts the poll ticker. */
	void SetController(UVentilatorController* InController);
	UVentilatorController* GetController() const { return Controller.Get(); }

	virtual void DeinitializeViewModel() override;
	virtual void BeginDestroy() override;

	// ---- Commands ----
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void Confirm();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void Cancel();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void Silence();

	/** Confirm and Cancel are enabled only with something pending. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Vent") bool CanConfirm() const { return bHasPending; }

	/** Opens a window, or closes it if it is already open. Clears the selection. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ToggleWindow(EVentWindow Window);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void CloseWindow() { ToggleWindow(EVentWindow::None); }

	/** Touches an item: selects it for adjusting (the knob, + / - and the keypad then act on it). Touching it again deselects. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SelectItem(int32 ItemId);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ClearSelection();
	bool HasSelection() const { return SelectedItem != VentItem::None; }

	/** One step up (+1) or down (-1). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void StepSelected(int32 Direction);

	/** Snaps to the item's step and range, then proposes it (settings) or applies it (alarm limits, height). The knob calls this. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void SetSelectedValue(float Value);

	/** The selected item's current value (the pending one for settings) and its knob range. False with nothing selected. */
	bool GetSelectedValue(float& OutValue, FMedXRDialRange& OutRange) const;

	/** A keypad key: 0-9, VentKey::Dot / Back / Clear / Enter. Enter applies the typed value like SetSelectedValue. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void PressKey(int32 Key);

	/** Modes window: proposes a mode (applies on Confirm). */
	void SelectMode(EVentMode Mode);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ChooseLowerLeft(EVentLowerLeft View) { SetLowerLeft(View); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ChooseLowerRight(EVentLowerRight View) { SetLowerRight(View); }

	// Tools, Additions and Patient windows.
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ToggleO2Enrichment();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ManualBreath();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ToggleSigh();
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ChoosePatientEffort(int32 Level);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Vent") void ChooseFemale(bool bInFemale);

	/** The selection changed, or the selected value changed some other way than the knob: the knob re-reads it. */
	FSimpleMulticastDelegate OnAdjustTargetChanged;

	// ---- Sub-viewmodels ----
	UMedXRAlarmViewModel* GetAlarm() const { return Alarm; }
	UMedXRVitalViewModel* GetPeakPressure() const { return PeakPressure; }
	UMedXRVitalViewModel* GetPEEP() const { return PEEP; }
	UMedXRVitalViewModel* GetTidalVolume() const { return TidalVolume; }
	UMedXRVitalViewModel* GetRespRate() const { return RespRate; }
	UMedXRVitalViewModel* GetMinuteVolume() const { return MinuteVolume; }
	UMedXRVitalViewModel* GetInspPressure() const { return InspPressure; }

	/** The six vitals in grid order: Ppeak, PEEP, VT / RR, MV, Pinsp. */
	TArray<UMedXRVitalViewModel*> GetVitals() const;

	// ---- G5-style screen ----
	UMedXRVitalViewModel* GetIERatio() const { return IERatio; }
	UMedXRVitalViewModel* GetMeanPressure() const { return MeanPressure; }
	UMedXRVitalViewModel* GetAutoPEEP() const { return AutoPEEP; }
	UMedXRVitalViewModel* GetStaticCompliance() const { return StaticCompliance; }
	UMedXRVitalViewModel* GetInspResistance() const { return InspResistance; }
	UMedXRVitalViewModel* GetOxygen() const { return Oxygen; }
	UMedXRVitalViewModel* GetSpontRate() const { return SpontRate; }

	/** Main monitoring parameters, top to bottom: Ppeak, ExpMinVol, VTE, fTotal, I:E. */
	TArray<UMedXRVitalViewModel*> GetMainMonitoring() const;

	/** Secondary list under the main parameters: PEEP/CPAP, Pmean, Oxygen, fSpont. */
	TArray<UMedXRVitalViewModel*> GetSecondaryMonitoring() const;

	/** Every monitored value, for the Monitoring window (16, in two columns of 8). */
	TArray<UMedXRVitalViewModel*> GetAllMonitoring() const;

	/** The four round controls on the right for the mode being set up: Vt or Pcontrol, Rate, PEEP/CPAP, Oxygen (SPONT: Psupport, PEEP/CPAP, Oxygen, Flowtrigger). */
	TArray<UMedXRVitalViewModel*> GetControls() const;

	/** Any touchable item by id (VentItem). */
	UVentItemViewModel* GetItem(int32 ItemId) const { return Items.IsValidIndex(ItemId) ? Items[ItemId].Get() : nullptr; }
	UVentItemViewModel* GetSettingItem(EVentSetting S) const { return GetItem(VentItem::FromSetting(S)); }
	UVentItemViewModel* GetLimitItem(EVentAlarmLimit L) const { return GetItem(VentItem::FromLimit(L)); }

	/** The patient's height (Patient window) and the ideal body weight it gives (Devine), for ml/kg. */
	float GetHeightCm() const { return HeightCm; }
	float GetIdealBodyWeightKg() const;

	/** Live, for the Dynamic Lung (reads the controller directly; cheap). */
	void GetDynamicLung(FVentDynamicLungState& Out) const;

	/** Live, for the Vent Status panel. */
	void GetVentStatus(FVentStatusState& Out) const;

	/**
	 * The last breath as a loop (P-V: x Paw, y volume; F-V: x volume, y flow in l/min) and the one before it, with the axis
	 * ranges. False before the first breath.
	 */
	bool GetLoopData(bool bPressureVolume, TArray<FVector2f>& OutCurrent, TArray<FVector2f>& OutPrevious, FVector2f& OutMin, FVector2f& OutMax) const;

	/** Re-reads everything from the controller. DeltaSeconds advances the "Confirmed" timers. Tests call it directly. */
	void Poll(float DeltaSeconds);

	/** Maps the controller's priority to the design system's (the UI never sees ventilator types). */
	static EMedXRAlarmPriority ToUIPriority(EVentAlarmPriority Priority);

	/** The G5 name of a mode: (S)CMV, P-CMV, SIMV, P-SIMV, SPONT. */
	static FText ModeDisplayName(EVentMode Mode);

	//~ Begin IMedXRWaveformSource
	virtual bool GetWaveformData(EMedXRWaveChannel Channel, FMedXRWaveformData& Out) const override;
	//~ End IMedXRWaveformSource

private:
	UFUNCTION() void HandlePendingChanged();
	UFUNCTION() void HandleSilenceChanged(bool bSilenced);
	UFUNCTION() void HandleAlarmsChanged(int32 AlarmMask);
	UFUNCTION() void HandleStateChanged(EVentState From, EVentState To);

	void Unbind();
	void StopTicker();
	void RefreshStatus();
	void RefreshAlarm();
	void RefreshVitals();
	void RefreshG5();
	void RefreshItems();
	void RefreshSelection();
	void RefreshWindows();
	bool IsItemAvailable(int32 ItemId, EVentMode Mode) const;
	void SetEntry(const FString& InEntry);

	/** Index into ConfirmedRemaining. */
	enum EVital : uint8 { VPeak, VPEEP, VTidal, VRate, VMinute, VInsp, VCount };

	UPROPERTY(Transient)
	TWeakObjectPtr<UVentilatorController> Controller;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true"))
	FText Title;

	/** "VENTILATING / VC", "STANDBY / VC -> PC" (drawn with a middle dot and an arrow). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true"))
	FText Status;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true"))
	bool bHasPending = false;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRAlarmViewModel> Alarm;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> PeakPressure;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> PEEP;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> TidalVolume;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> RespRate;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> MinuteVolume;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> InspPressure;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText ModeName;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText PatientGroup;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bModePending = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bVentilating = false;

	// Screen UI state.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) EVentWindow OpenWindow = EVentWindow::None;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) int32 SelectedItem = VentItem::None;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SelLabel;
	/** The selected value, or what is being typed. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SelValue;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SelUnit;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SelRange;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SelHint;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bSelPending = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bEntering = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) EVentLowerLeft LowerLeft = EVentLowerLeft::DynamicLung;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) EVentLowerRight LowerRight = EVentLowerRight::Volume;
	/** EVentMode as int: the applied mode and the one being set up (equal unless a mode change is pending). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) int32 ActiveMode = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) int32 PendingMode = 0;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText ModeInfo;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText EventsText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText SystemText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText ToolsText;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) FText PatientInfo;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bSighOn = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bO2Enrichment = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) bool bFemale = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) int32 PatientEffortLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> IERatio;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> MeanPressure;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> AutoPEEP;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> StaticCompliance;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> InspResistance;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> Oxygen;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> SpontRate;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> SpontMinuteVolume;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> ExpTimeConstant;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> RapidShallow;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TObjectPtr<UMedXRVitalViewModel> VtPerKg;

	/** Every touchable item, indexed by VentItem id. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Vent", meta = (AllowPrivateAccess = "true")) TArray<TObjectPtr<UVentItemViewModel>> Items;

	float ConfirmedRemaining[VCount] = {};
	float ItemConfirmedRemaining[VentItem::Count] = {};
	FString Entry;
	float HeightCm = 175.f;
	float InZoneSeconds = 0.f;
	int32 EventsRevision = INDEX_NONE;
	FTSTicker::FDelegateHandle TickerHandle;
};
