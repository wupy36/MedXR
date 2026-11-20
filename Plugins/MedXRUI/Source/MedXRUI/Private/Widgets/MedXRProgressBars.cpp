#include "Widgets/MedXRProgressBars.h"

#include "Rendering/DrawElements.h"
#include "Style/MedXRStyle.h"
#include "Style/MedXRTokens.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

class SMedXRProgressBars : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMedXRProgressBars) {}
	SLATE_END_ARGS()

	static constexpr float BarHeight = 6.f;
	static constexpr float Gap = 8.f;

	void Construct(const FArguments&)
	{
		DoneBrush = MedXRStyle::Rounded(MedXRStyle::Color(EMedXRColor::BrandTeal), BarHeight * 0.5f);
		TodoBrush = MedXRStyle::Rounded(MedXRStyle::Color(EMedXRColor::Surface200), BarHeight * 0.5f);
	}

	void SetProgress(int32 InDone, int32 InTotal)
	{
		InTotal = FMath::Max(0, InTotal);
		InDone = FMath::Clamp(InDone, 0, InTotal);
		if (InDone != Done || InTotal != Total)
		{
			Done = InDone;
			Total = InTotal;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool) const override
	{
		if (Total <= 0)
		{
			return LayerId;
		}
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		const float BarWidth = FMath::Max(0.f, (Size.X - Gap * (Total - 1)) / Total);
		if (BarWidth < 0.5f) // zero-size geometry: nothing visible to draw
		{
			return LayerId;
		}
		const float Y = FMath::Max(0.f, (Size.Y - BarHeight) * 0.5f);
		const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
		for (int32 K = 0; K < Total; ++K)
		{
			const FSlateBrush& Brush = K < Done ? DoneBrush : TodoBrush;
			FSlateDrawElement::MakeBox(Out, LayerId,
				Geometry.ToPaintGeometry(FVector2f(BarWidth, BarHeight), FSlateLayoutTransform(FVector2f(K * (BarWidth + Gap), Y))),
				&Brush, ESlateDrawEffect::None, Brush.GetTint(InWidgetStyle) * Tint);
		}
		return LayerId;
	}

protected:
	virtual FVector2D ComputeDesiredSize(float) const override
	{
		// Width comes from the parent; a minimum keeps bars visible in a shrink-wrapped slot.
		return FVector2D(FMath::Max(1, Total) * 24.0 + FMath::Max(0, Total - 1) * Gap, BarHeight);
	}

private:
	FSlateBrush DoneBrush;
	FSlateBrush TodoBrush;
	int32 Done = 0;
	int32 Total = 0;
};

TSharedRef<SWidget> UMedXRProgressBars::RebuildWidget()
{
	MyBars = SNew(SMedXRProgressBars);
	MyBars->SetProgress(Done, Total);
	return MyBars.ToSharedRef();
}

void UMedXRProgressBars::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (MyBars.IsValid())
	{
		MyBars->SetProgress(Done, Total);
	}
}

void UMedXRProgressBars::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyBars.Reset();
}

void UMedXRProgressBars::SetProgress(int32 InDone, int32 InTotal)
{
	Total = FMath::Max(0, InTotal);
	Done = FMath::Clamp(InDone, 0, Total);
	if (MyBars.IsValid())
	{
		MyBars->SetProgress(Done, Total);
	}
}

#if WITH_EDITOR
const FText UMedXRProgressBars::GetPaletteCategory()
{
	return LOCTEXT("PaletteMedXR", "MedXR");
}
#endif

#undef LOCTEXT_NAMESPACE
