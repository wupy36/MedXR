#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "ViewModels/MedXRViewModel.h"
#include "VentilatorController.h"
#include "Widgets/Components/MedXRWaveform.h"
#include "VentScreenViewModel.generated.h"

/**
 * The ventilator screen's viewmodel: title and status row, the alarm banner, six vitals, the waveform source and
 * Confirm / Cancel for pending settings.
 *
 * Model: one UVentilatorController (SetController). Reacts to OnPendingChanged, OnSilenceChanged, OnAlarmsChanged and
 * OnStateChanged; polls at RefreshHz only for the per-breath numbers, the silence countdown and the "Confirmed" fade.
 * The waveform graph pulls samples straight from the controller's ring buffer (GetWaveformData).
 *
 * Owns: its sub-viewmodels (alarm + six vitals) and a core-ticker registration.
 * Must not: reference widgets; change settings except through the controller's Confirm/Cancel/Silence paths.
 * Threading: game thread only.
 */
UCLASS(BlueprintType)
class MEDXRVENTILATOR_API UVentScreenViewModel : public UMedXRViewModel, public IMedXRWaveformSource
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Status)
	MEDXR_VM_FIELD(bool, bHasPending)

public:
	UVentScreenViewModel();

	/** How long a vital shows "Confirmed" after Confirm. */
	static constexpr float ConfirmedSeconds = 2.f;

	/** Silence duration for the banner's Silence button (the design system: 2 min). */
	static constexpr float SilenceSeconds = 120.f;

	/** Vitals update rate (design system: 2-4 Hz). */
	static constexpr float RefreshHz = 4.f;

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

	/** Re-reads everything from the controller. DeltaSeconds advances the "Confirmed" timers. Tests call it directly. */
	void Poll(float DeltaSeconds);

	/** Maps the controller's priority to the design system's (the UI never sees ventilator types). */
	static EMedXRAlarmPriority ToUIPriority(EVentAlarmPriority Priority);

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

	float ConfirmedRemaining[VCount] = {};
	FTSTicker::FDelegateHandle TickerHandle;
};
