#pragma once

#include "CoreMinimal.h"
#include "CommonTextBlock.h"
#include "Style/MedXRStyle.h"
#include "MedXRTextStyles.generated.h"

/**
 * CommonUI text styles for the Med XR Open Suite type scale.
 * Atkinson Hyperlegible for all UI text; IBM Plex Mono for ventilator numerics only. Text is ink (#e6edf2)
 * on surfaces, never pure white; captions and units are ink-muted. Sizes are the design-system px values
 * converted to Slate points (x0.75).
 *
 * Pick these in any CommonTextBlock's Style, or as a CommonButtonStyle's text styles.
 * Colour variants exist for the combinations the components use; for state colours (amber/red/teal)
 * UMedXRText overrides the colour with a token.
 */
UCLASS(Abstract, ClassGroup = "MedXR", meta = (Category = "MedXR Text Style"))
class MEDXRUI_API UMedXRTextStyle : public UCommonTextStyle
{
	GENERATED_BODY()

public:
	EMedXRTypeStyle GetTypeStyle() const { return TypeStyle; }

protected:
	void Configure(EMedXRTypeStyle InStyle, EMedXRColor InColor);

	UPROPERTY(VisibleDefaultsOnly, Category = "MedXR")
	EMedXRTypeStyle TypeStyle = EMedXRTypeStyle::Body;

	UPROPERTY(VisibleDefaultsOnly, Category = "MedXR")
	EMedXRColor ColorToken = EMedXRColor::Ink;
};

/** 48/52 bold. Module title on the hub and the start card of each module. */
UCLASS(meta = (DisplayName = "MedXR Display"))
class MEDXRUI_API UMedXRTextStyle_Display : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Display();
};

/** 32/38 bold. Panel titles. */
UCLASS(meta = (DisplayName = "MedXR Title"))
class MEDXRUI_API UMedXRTextStyle_Title : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Title();
};

/** 24/30 bold. Step headers and section heads inside a panel. */
UCLASS(meta = (DisplayName = "MedXR Heading"))
class MEDXRUI_API UMedXRTextStyle_Heading : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Heading();
};

/** 20/28 regular. Instructions and feedback; the smallest size for anything a learner must read. */
UCLASS(meta = (DisplayName = "MedXR Body"))
class MEDXRUI_API UMedXRTextStyle_Body : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Body();
};

/** Body in ink-muted: hub subtitle and secondary sentences. */
UCLASS(meta = (DisplayName = "MedXR Body (Muted)"))
class MEDXRUI_API UMedXRTextStyle_BodyMuted : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_BodyMuted();
};

/** 18/24 bold, 0.04em tracking. Button and dial labels (set in caps). */
UCLASS(meta = (DisplayName = "MedXR Label"))
class MEDXRUI_API UMedXRTextStyle_Label : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Label();
};

/** Label in surface-000, for text on brand-teal, signal-amber and signal-red fills. */
UCLASS(meta = (DisplayName = "MedXR Label (On Accent)"))
class MEDXRUI_API UMedXRTextStyle_LabelOnAccent : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_LabelOnAccent();
};

/** Label in ink-muted: disabled buttons. */
UCLASS(meta = (DisplayName = "MedXR Label (Muted)"))
class MEDXRUI_API UMedXRTextStyle_LabelMuted : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_LabelMuted();
};

/** 16/22 regular, ink-muted. Units, leader-line labels, hints. Not for instructions. */
UCLASS(meta = (DisplayName = "MedXR Caption"))
class MEDXRUI_API UMedXRTextStyle_Caption : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Caption();
};

/** 16/22 bold, ink-muted. Vital labels, waveform heads, the "Module · Step n of N" line's emphasis. */
UCLASS(meta = (DisplayName = "MedXR Caption (Strong)"))
class MEDXRUI_API UMedXRTextStyle_CaptionStrong : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_CaptionStrong();
};

/** 40/44 IBM Plex Mono semibold, tabular. Live ventilator numerics. */
UCLASS(meta = (DisplayName = "MedXR Vital"))
class MEDXRUI_API UMedXRTextStyle_Vital : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_Vital();
};

/** 16/22 IBM Plex Mono, ink-muted. Setpoints under a vital ("set 450"). */
UCLASS(meta = (DisplayName = "MedXR Vital (Small)"))
class MEDXRUI_API UMedXRTextStyle_VitalSmall : public UMedXRTextStyle
{
	GENERATED_BODY()

public:
	UMedXRTextStyle_VitalSmall();
};

namespace MedXRStyle
{
	/** The text style class for a type style in its default colour. */
	MEDXRUI_API TSubclassOf<UCommonTextStyle> TextStyleClass(EMedXRTypeStyle Style);
}
