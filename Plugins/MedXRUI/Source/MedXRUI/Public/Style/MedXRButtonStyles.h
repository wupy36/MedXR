#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "MedXRButtonStyles.generated.h"

/**
 * CommonUI button styles for the Med XR Open Suite Button, SegmentedControl and ModuleCard.
 *
 * Button rules from the design system:
 *  - Never smaller than xr-target-min (64 px), radius-md corners, 0 x space-6 padding, label style in caps.
 *  - primary = brand-teal (once per panel, the action that moves the step forward); secondary = surface-200;
 *    danger = signal-red (alarm actions such as Silence only).
 *  - Ray hover draws a 3 px ink outline. Hover is never a colour change, so it never looks like a state.
 *  - Disabled = surface-200 with ink-muted text, no outline.
 *  - Text on teal/amber/red fills is surface-000.
 */
UCLASS(Abstract, ClassGroup = "MedXR", meta = (Category = "MedXR Button Style"))
class MEDXRUI_API UMedXRButtonStyle : public UCommonButtonStyle
{
	GENERATED_BODY()

protected:
	/** Fill per state; hover adds the 3 px ink outline. */
	void ConfigureFilled(const FLinearColor& Fill, const FLinearColor& PressedFill, TSubclassOf<UCommonTextStyle> TextStyle);
};

/** brand-teal fill, surface-000 label. */
UCLASS(meta = (DisplayName = "MedXR Button Primary"))
class MEDXRUI_API UMedXRButtonStyle_Primary : public UMedXRButtonStyle
{
	GENERATED_BODY()

public:
	UMedXRButtonStyle_Primary();
};

/** surface-200 fill, ink label. The default button. */
UCLASS(meta = (DisplayName = "MedXR Button Secondary"))
class MEDXRUI_API UMedXRButtonStyle_Secondary : public UMedXRButtonStyle
{
	GENERATED_BODY()

public:
	UMedXRButtonStyle_Secondary();
};

/** signal-red fill, surface-000 label. Alarm actions only. */
UCLASS(meta = (DisplayName = "MedXR Button Danger"))
class MEDXRUI_API UMedXRButtonStyle_Danger : public UMedXRButtonStyle
{
	GENERATED_BODY()

public:
	UMedXRButtonStyle_Danger();
};

/**
 * One option of a SegmentedControl: 64 px tall, 168 px wide minimum, radius-sm, transparent at rest
 * (the control's surface-200 track shows through), brand-teal with surface-000 text when selected.
 */
UCLASS(meta = (DisplayName = "MedXR Button Segment"))
class MEDXRUI_API UMedXRButtonStyle_Segment : public UMedXRButtonStyle
{
	GENERATED_BODY()

public:
	UMedXRButtonStyle_Segment();
};

/** Invisible hit area for a ModuleCard face. The card draws its own ring for hover/selected. */
UCLASS(meta = (DisplayName = "MedXR Button Card Face"))
class MEDXRUI_API UMedXRButtonStyle_CardFace : public UMedXRButtonStyle
{
	GENERATED_BODY()

public:
	UMedXRButtonStyle_CardFace();
};
