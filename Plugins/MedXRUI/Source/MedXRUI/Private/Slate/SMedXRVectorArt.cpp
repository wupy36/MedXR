#include "Slate/SMedXRVectorArt.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void SMedXRVectorArt::Construct(const FArguments& InArgs)
{
	Art = InArgs._Art;
	Color = InArgs._Color;
	AccentColor = InArgs._AccentColor;
	DesiredSize = InArgs._DesiredSize;
	StrokeScale = InArgs._StrokeScale;
}

void SMedXRVectorArt::SetArt(const FMedXRVectorArt& InArt)
{
	Art = InArt;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMedXRVectorArt::SetColor(const TAttribute<FSlateColor>& InColor)
{
	SetAttribute(Color, InColor, EInvalidateWidgetReason::Paint);
}

void SMedXRVectorArt::SetAccentColor(const TAttribute<FSlateColor>& InColor)
{
	SetAttribute(AccentColor, InColor, EInvalidateWidgetReason::Paint);
}

void SMedXRVectorArt::SetDesiredSize(const FVector2D& InSize)
{
	if (DesiredSize != InSize)
	{
		DesiredSize = InSize;
		Invalidate(EInvalidateWidgetReason::Layout);
	}
}

void SMedXRVectorArt::PaintConvexFill(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry,
	const TArray<FVector2f>& Points, const FLinearColor& InColor)
{
	if (Points.Num() < 3 || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		return;
	}
	// A polygon collapsed to a point or a line (zero-size geometry) draws nothing and only risks empty batches.
	const FBox2f Bounds(Points);
	const FVector2f Extent = Bounds.GetSize();
	if (Extent.X < UE_KINDA_SMALL_NUMBER || Extent.Y < UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	static const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	const FSlateRenderTransform& Xf = Geometry.GetAccumulatedRenderTransform();
	const FColor Packed = InColor.ToFColor(true);

	TArray<FSlateVertex> Verts;
	TArray<SlateIndex> Indexes;
	Verts.Reserve(Points.Num());
	Indexes.Reserve((Points.Num() - 2) * 3);
	for (const FVector2f& P : Points)
	{
		Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Xf, P, FVector2f(0.5f, 0.5f), Packed));
	}
	for (int32 K = 1; K + 1 < Points.Num(); ++K)
	{
		Indexes.Add(0);
		Indexes.Add(static_cast<SlateIndex>(K));
		Indexes.Add(static_cast<SlateIndex>(K + 1));
	}
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, Verts, Indexes, nullptr, 0, 0);

	// Anti-aliased rim so the triangle fan does not look jagged.
	TArray<FVector2f> Rim = Points;
	Rim.Add(Points[0]);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), MoveTemp(Rim), ESlateDrawEffect::None, InColor, true, 1.f);
}

bool SMedXRVectorArt::IsDrawablePolyline(const TArray<FVector2f>& Points)
{
	for (int32 K = 1; K < Points.Num(); ++K)
	{
		if (FVector2f::DistSquared(Points[K - 1], Points[K]) > UE_KINDA_SMALL_NUMBER * UE_KINDA_SMALL_NUMBER)
		{
			return true;
		}
	}
	return false;
}

void SMedXRVectorArt::DashPolyline(const TArray<FVector2f>& Points, float On, float Off, TArray<TArray<FVector2f>>& OutDashes)
{
	OutDashes.Reset();
	if (Points.Num() < 2 || On <= 0.f)
	{
		OutDashes.Add(Points);
		return;
	}
	bool bDrawing = true;
	float Remaining = On;
	TArray<FVector2f> Current = { Points[0] };
	for (int32 K = 1; K < Points.Num(); ++K)
	{
		FVector2f A = Points[K - 1];
		const FVector2f B = Points[K];
		float SegLen = FVector2f::Distance(A, B);
		while (SegLen > 0.f)
		{
			if (SegLen <= Remaining)
			{
				Remaining -= SegLen;
				if (bDrawing) Current.Add(B);
				break;
			}
			const FVector2f Split = A + (B - A) * (Remaining / SegLen);
			if (bDrawing)
			{
				Current.Add(Split);
				OutDashes.Add(MoveTemp(Current));
				Current.Reset();
			}
			else
			{
				Current = { Split };
			}
			SegLen -= Remaining;
			A = Split;
			bDrawing = !bDrawing;
			Remaining = bDrawing ? On : Off;
		}
	}
	if (bDrawing && Current.Num() >= 2)
	{
		OutDashes.Add(MoveTemp(Current));
	}
}

int32 SMedXRVectorArt::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (Art.IsEmpty() || Art.ViewSize.X <= 0.f || Art.ViewSize.Y <= 0.f)
	{
		return LayerId;
	}
	const FVector2f Local = FVector2f(AllottedGeometry.GetLocalSize());
	const float Scale = FMath::Min(Local.X / Art.ViewSize.X, Local.Y / Art.ViewSize.Y);
	if (!(Scale > UE_KINDA_SMALL_NUMBER)) // zero-size geometry (e.g. a screen's first frame) or NaN
	{
		return LayerId;
	}
	const FVector2f Offset = (Local - Art.ViewSize * Scale) * 0.5f;
	auto Map = [&](const FVector2f& P) { return (P - Art.ViewMin) * Scale + Offset; };

	const FLinearColor Opacity(1.f, 1.f, 1.f, InWidgetStyle.GetColorAndOpacityTint().A);
	const FLinearColor Main = Color.Get().GetColor(InWidgetStyle) * Opacity;
	const FLinearColor Accent = AccentColor.Get().GetColor(InWidgetStyle) * Opacity;
	const float Thickness = FMath::Max(1.f, Art.StrokeWidth * StrokeScale * Scale);

	TArray<FVector2f> Mapped;
	TArray<TArray<FVector2f>> Dashes;
	for (const FMedXRVectorElement& E : Art.Elements)
	{
		const FLinearColor& Tint = E.bAccent ? Accent : Main;
		Mapped.Reset(E.Points.Num() + 1);
		for (const FVector2f& P : E.Points)
		{
			Mapped.Add(Map(P));
		}
		if (E.bFill)
		{
			PaintConvexFill(OutDrawElements, LayerId, AllottedGeometry, Mapped, Tint);
			continue;
		}
		if (E.bClosed && Mapped.Num() > 1)
		{
			// Copy first: Add() asserts on (and could reallocate under) a reference into the same array.
			const FVector2f First = Mapped[0];
			Mapped.Add(First);
		}
		DashPolyline(Mapped, E.DashOn * Scale, E.DashOff * Scale, Dashes);
		for (TArray<FVector2f>& Dash : Dashes)
		{
			if (!IsDrawablePolyline(Dash))
			{
				continue;
			}
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Dash),
				ESlateDrawEffect::None, Tint, true, Thickness);
		}
	}
	return LayerId;
}
