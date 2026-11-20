#pragma once

#include "CoreMinimal.h"
#include "Training/MedXRTrainingTypes.h"
#include "MedXRVectorArt.generated.h"

/** The design system's icon set (24 x 24 viewBox, 2 px stroke, round caps). */
// ScriptName: Python strips the E/U prefixes, so EMedXRIcon and UMedXRIcon would both be "MedXRIcon".
UENUM(BlueprintType, meta = (ScriptName = "MedXRIconId"))
enum class EMedXRIcon : uint8
{
	None,
	Check,
	Cross,
	Alert,
	/** Filled triangle with marks in the accent colour (high-priority alarm). */
	AlertFilled,
	Info,
	Hand,
	Clock,
	Lock,
	Play,
	Gear,
	User,
	Target,
	/** Counter-clockwise arrow (pause > Restart). Not in the design bundle; drawn in its 24 px, 2 px stroke style. */
	Restart,
	/** House (pause > Return to hub). Not in the design bundle; same style. */
	Home,
};

/** One drawable piece of vector art, in view-box units. */
struct MEDXRUI_API FMedXRVectorElement
{
	TArray<FVector2f> Points;
	bool bFill = false;
	bool bClosed = false;
	/** Drawn in the widget's accent colour instead of its main colour. */
	bool bAccent = false;
	/** Dash pattern in view-box units; 0 = solid. */
	float DashOn = 0.f;
	float DashOff = 0.f;
};

/**
 * Vector art built from SVG-style primitives, drawn by SMedXRVectorArt.
 * Paths are tessellated once on creation; painting only transforms points.
 */
struct MEDXRUI_API FMedXRVectorArt
{
	FVector2f ViewMin = FVector2f::ZeroVector;
	FVector2f ViewSize = FVector2f(24.f, 24.f);
	/** Stroke width in view-box units. */
	float StrokeWidth = 2.f;
	TArray<FMedXRVectorElement> Elements;

	/**
	 * Adds an SVG path. Strokes by default; zero-length subpaths ("v.01") become round dots like SVG round caps.
	 * Returns false (and adds nothing) if the path does not parse.
	 */
	bool AddPath(const FString& D, bool bFill = false, bool bAccent = false);
	void AddCircle(const FVector2f& Center, float Radius, bool bFill = false, bool bAccent = false, float DashOn = 0.f, float DashOff = 0.f);
	void AddRoundRect(const FVector2f& Min, const FVector2f& Size, float Radius, bool bFill = true, bool bAccent = false);

	bool IsEmpty() const { return Elements.Num() == 0; }
};

namespace MedXRVectorArt
{
	/**
	 * Parses SVG path data with M L H V Z A commands (absolute and relative, implicit repeats, packed arc flags
	 * such as "a1.5 1.5 0 013 0") into polylines. Arcs are tessellated.
	 */
	MEDXRUI_API bool ParsePath(const FString& D, TArray<TArray<FVector2f>>& OutSubpaths, TArray<bool>& OutClosed);

	/** Shared, immutable icon art. None returns empty art. */
	MEDXRUI_API const FMedXRVectorArt& Icon(EMedXRIcon Icon);

	/** ModuleCard art: the bone (anatomy) or a pressure trace (ventilator). */
	MEDXRUI_API const FMedXRVectorArt& ModuleArt(EMedXRModuleArt Art);

	/** The SnapTarget bone silhouette, viewBox 0 -2 220 100, as filled shapes. */
	MEDXRUI_API const FMedXRVectorArt& BoneShapes();

	/** The design system's synthetic volume-control breath (0..1, flow is -1..1). Phase is 0..1 of one breath. */
	MEDXRUI_API float SampleBreath(bool bFlow, float Phase, float InspFraction = 0.33f);
}
