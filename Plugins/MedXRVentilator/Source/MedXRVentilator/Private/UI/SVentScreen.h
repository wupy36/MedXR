#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class UVentilatorController;

/**
 * Ventilator display: Paw / Flow / Volume traces plus numeric readouts and an alarm banner.
 * Drawn with FSlateDrawElement::MakeLines in OnPaint (three line elements, not hundreds of widgets).
 * Reads the controller; never writes. Redraw rate is set on the owning widget component (30 Hz by default).
 * Alarm state is shown with colour + icon + text, never colour alone.
 */
class SVentScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SVentScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<const UVentilatorController>, Controller)
		SLATE_ARGUMENT(FVector2D, DrawSize)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return DrawSize; }

private:
	TWeakObjectPtr<const UVentilatorController> Controller;
	FVector2D DrawSize = FVector2D(1024, 600);

	// Reused every paint to avoid allocations.
	mutable TArray<FVector2f> PawPts;
	mutable TArray<FVector2f> FlowPts;
	mutable TArray<FVector2f> VolPts;
};
