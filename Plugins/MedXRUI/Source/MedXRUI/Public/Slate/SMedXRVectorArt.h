#pragma once

#include "CoreMinimal.h"
#include "Style/MedXRVectorArt.h"
#include "Widgets/SLeafWidget.h"

/**
 * Draws FMedXRVectorArt: strokes as anti-aliased lines, fills as triangle fans (shapes are convex) with an
 * anti-aliased edge. The art keeps its aspect ratio and is centred in the allotted space.
 */
class MEDXRUI_API SMedXRVectorArt : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMedXRVectorArt)
		: _Color(FLinearColor::White)
		, _AccentColor(FLinearColor::Red)
		, _DesiredSize(FVector2D(24.0, 24.0))
		, _StrokeScale(1.f)
	{}
		/** The art is copied. */
		SLATE_ARGUMENT(FMedXRVectorArt, Art)
		SLATE_ATTRIBUTE(FSlateColor, Color)
		SLATE_ATTRIBUTE(FSlateColor, AccentColor)
		SLATE_ARGUMENT(FVector2D, DesiredSize)
		/** Multiplies the art's stroke width (e.g. the 3 px waveform trace). */
		SLATE_ARGUMENT(float, StrokeScale)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetArt(const FMedXRVectorArt& InArt);
	void SetColor(const TAttribute<FSlateColor>& InColor);
	void SetAccentColor(const TAttribute<FSlateColor>& InColor);
	void SetDesiredSize(const FVector2D& InSize);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/**
	 * Draws a convex polygon as a filled triangle fan. Points are in local (layout) space.
	 * Shared with other MedXR Slate widgets (waveforms, bone art).
	 */
	static void PaintConvexFill(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry,
		const TArray<FVector2f>& Points, const FLinearColor& Color);

	/**
	 * True when MakeLines would emit geometry: 2+ points with some non-zero length. Degenerate lines (e.g. any art at
	 * zero size on a screen's first frame) make a zero-index render batch, which asserts in the RHI renderer.
	 */
	static bool IsDrawablePolyline(const TArray<FVector2f>& Points);

	/** Splits a polyline into dashes (On/Off in the same units as the points). */
	static void DashPolyline(const TArray<FVector2f>& Points, float On, float Off, TArray<TArray<FVector2f>>& OutDashes);

protected:
	virtual FVector2D ComputeDesiredSize(float) const override { return DesiredSize; }

private:
	FMedXRVectorArt Art;
	TAttribute<FSlateColor> Color;
	TAttribute<FSlateColor> AccentColor;
	FVector2D DesiredSize = FVector2D(24.0, 24.0);
	float StrokeScale = 1.f;
};
