#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "MedXRAlarmBanner.generated.h"

class UBorder;
class UMedXRButton;
class UMedXRIcon;
class UMedXRText;

/**
 * AlarmBanner (520 px): icon, title, optional body, and a Silence button when the alarm allows it.
 *  - High: signal-red, filled triangle, pulses at ~2 Hz.
 *  - Medium: signal-amber, outline triangle, steady.
 *  - Low (advisory): surface-200, cyan info icon and title.
 * Priority None collapses the banner. Text on red/amber is surface-000.
 *
 * Viewmodel: UMedXRAlarmViewModel. Silence calls Silence().
 */
UCLASS(meta = (DisplayName = "MedXR Alarm Banner"))
class MEDXRUI_API UMedXRAlarmBanner : public UMedXRView
{
	GENERATED_BODY()

public:
	/** Pulse rate for high-priority alarms (Hz). 0 disables (reduced-motion comfort option). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Alarm", meta = (ClampMin = "0"))
	float PulseHz = 2.f;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandleSilence();

	UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> AlarmIcon;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> BodyText;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> SilenceButton;

	FLinearColor Fill = FLinearColor::Transparent;
	float PulseTime = 0.f;
	bool bPulsing = false;
};
