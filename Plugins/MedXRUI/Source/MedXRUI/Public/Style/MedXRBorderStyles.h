#pragma once

#include "CoreMinimal.h"
#include "CommonBorder.h"
#include "MedXRBorderStyles.generated.h"

/**
 * CommonUI border styles for the design system's surfaces.
 * Panels sit on surface-100, raised controls on surface-200, data wells on surface-000. Never pure black.
 */
UCLASS(Abstract, ClassGroup = "MedXR", meta = (Category = "MedXR Border Style"))
class MEDXRUI_API UMedXRBorderStyle : public UCommonBorderStyle
{
	GENERATED_BODY()
};

/** World-space panel: surface-100, radius-lg, 2 px surface-200 inset ring (StepCard, ModuleCard, results). */
UCLASS(meta = (DisplayName = "MedXR Border Panel"))
class MEDXRUI_API UMedXRBorderStyle_Panel : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_Panel();
};

/** Screen-sized panel without the ring: hub, settings, ventilator chassis. */
UCLASS(meta = (DisplayName = "MedXR Border Panel Plain"))
class MEDXRUI_API UMedXRBorderStyle_PanelPlain : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_PanelPlain();
};

/** Raised element on a panel: surface-200, radius-md (VitalReadout, rows, segmented-control track). */
UCLASS(meta = (DisplayName = "MedXR Border Raised"))
class MEDXRUI_API UMedXRBorderStyle_Raised : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_Raised();
};

/** Data well: surface-000, radius-md (Waveform). */
UCLASS(meta = (DisplayName = "MedXR Border Well"))
class MEDXRUI_API UMedXRBorderStyle_Well : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_Well();
};

/** Art well at the top of a ModuleCard: surface-000 with radius-lg top corners only. */
UCLASS(meta = (DisplayName = "MedXR Border Art Well"))
class MEDXRUI_API UMedXRBorderStyle_ArtWell : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_ArtWell();
};

/** Small chip: surface-200, radius-sm (mode chip, value fields). */
UCLASS(meta = (DisplayName = "MedXR Border Chip"))
class MEDXRUI_API UMedXRBorderStyle_Chip : public UMedXRBorderStyle
{
	GENERATED_BODY()

public:
	UMedXRBorderStyle_Chip();
};
