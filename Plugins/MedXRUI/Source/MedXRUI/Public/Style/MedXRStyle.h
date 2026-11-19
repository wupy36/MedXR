#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "MedXRStyle.generated.h"

/** The design system's colour tokens. Values come from MedXRTokens.h (generated from tokens.json). */
UENUM(BlueprintType)
enum class EMedXRColor : uint8
{
	Surface000,
	Surface100,
	Surface200,
	Ink,
	InkMuted,
	BrandTeal,
	Bone,
	SignalAmber,
	SignalRed,
	SignalCyan,
};

/** The design system's type styles, plus CaptionStrong (16px bold: vital labels, waveform heads) and VitalSmall (16px mono: setpoints). */
UENUM(BlueprintType)
enum class EMedXRTypeStyle : uint8
{
	Display,
	Title,
	Heading,
	Body,
	Label,
	Caption,
	CaptionStrong,
	Vital,
	VitalSmall,
};

/**
 * UI asset locations (Project Settings > Plugins > MedXR UI).
 * Fonts are Composite Font assets imported by Content/Python/medxr_ui_assets.py from Art/Fonts.
 * Until they exist, text falls back to the engine font so the UI still works.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MedXR UI"))
class MEDXRUI_API UMedXRUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Atkinson Hyperlegible, typefaces "Regular" (400) and "Bold" (700). */
	UPROPERTY(Config, EditAnywhere, Category = "Fonts", meta = (AllowedClasses = "/Script/Engine.Font"))
	FSoftObjectPath SansFont = FSoftObjectPath(TEXT("/Game/MedXR/UI/Fonts/F_MedXRSans.F_MedXRSans"));

	/** IBM Plex Mono, typefaces "Regular" (400) and "SemiBold" (600). Ventilator numerics only. */
	UPROPERTY(Config, EditAnywhere, Category = "Fonts", meta = (AllowedClasses = "/Script/Engine.Font"))
	FSoftObjectPath MonoFont = FSoftObjectPath(TEXT("/Game/MedXR/UI/Fonts/F_MedXRMono.F_MedXRMono"));

	/** How often world-space panels re-render. Waveforms need ~30 Hz; static panels could go lower. */
	UPROPERTY(Config, EditAnywhere, Category = "Panels", meta = (ClampMin = "5", ClampMax = "90", Units = "Hz"))
	float PanelRedrawHz = 30.f;
};

/**
 * Token access for C++ widgets. Everything visual in MedXRUI goes through here or the CommonUI style
 * classes, so the design system has one entry point.
 */
namespace MedXRStyle
{
	/** UMG/Slate font sizes are points at 96 DPI: px * 72 / 96. */
	constexpr float PxToPoints = 0.75f;

	MEDXRUI_API FLinearColor Color(EMedXRColor Token);

	/** Font for a type style: the project font when imported, otherwise the engine default at the same size. */
	MEDXRUI_API FSlateFontInfo Font(EMedXRTypeStyle Style);

	/** Line height relative to the font's natural height, from the style's px line height. */
	MEDXRUI_API float LineHeightPercentage(EMedXRTypeStyle Style);

	/** Default text colour for a type style (captions and setpoints are muted). */
	MEDXRUI_API EMedXRColor DefaultColor(EMedXRTypeStyle Style);

	/** Rounded rectangle, optional inside outline. Radius in px. */
	MEDXRUI_API FSlateBrush Rounded(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);

	/** Per-corner radii: top-left, top-right, bottom-right, bottom-left. */
	MEDXRUI_API FSlateBrush RoundedCorners(const FLinearColor& Fill, const FVector4& Radii);

	MEDXRUI_API FSlateBrush NoDraw();

	/** sRGB-correct alpha variant of a token. */
	inline FLinearColor WithAlpha(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }
}
