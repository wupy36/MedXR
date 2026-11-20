#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "MedXRVitalReadout.generated.h"

class UBorder;
class UMedXRIcon;
class UMedXRText;

/**
 * VitalReadout (168 px): label + state tag, mono value, unit, optional "set X".
 * States: changed = amber ring/head + "SET?"; confirmed = teal head + check; alarm = red ring/head/value + alert.
 *
 * Viewmodel: UMedXRVitalViewModel.
 */
UCLASS(meta = (DisplayName = "MedXR Vital Readout"))
class MEDXRUI_API UMedXRVitalReadout : public UMedXRView
{
	GENERATED_BODY()

public:
	/**
	 * Keeps the setpoint line's space when there is no setpoint (hidden instead of collapsed), so readouts in a grid
	 * stay the same height whether or not they show "set X".
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|VitalReadout")
	void SetReserveSetpointSpace(bool bReserve);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|VitalReadout")
	bool bReserveSetpointSpace = false;

	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> LabelText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> TagText;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> TagIcon;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> ValueText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> UnitText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> SetpointText;
};
