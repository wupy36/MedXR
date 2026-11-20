#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Slate/SMedXRVectorArt.h"
#include "Style/MedXRVectorArt.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "Widgets/SWindow.h"

/**
 * Paints vector art headlessly: OnPaint is called directly into a window element list with a dummy FPaintArgs, so
 * the test works under UnrealEditor-Cmd -nullrhi (no render target or RHI needed). Every icon, every module art and
 * the bone shapes are painted at several sizes, including zero and degenerate geometry. This is what caught (or
 * would have caught) the closed-path "Add an element of the same array" assert in SMedXRVectorArt::OnPaint.
 */
namespace MedXRVectorArtPaintTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	struct FPaintCount
	{
		int32 Lines = 0;
		int32 CustomVerts = 0;
		/** Elements the RHI renderer would batch with zero indices. Must always be 0. */
		int32 Degenerate = 0;
	};

	/** Paints Art once at Size (and LayoutScale) and returns how many draw elements were emitted. */
	FPaintCount Paint(const TSharedRef<SWindow>& Window, const FMedXRVectorArt& Art, const FVector2D& Size, float LayoutScale = 1.f)
	{
		const TSharedRef<SMedXRVectorArt> Widget = SNew(SMedXRVectorArt)
			.Art(Art)
			.Color(FLinearColor::White)
			.AccentColor(FLinearColor::Red)
			.DesiredSize(Size);

		FSlateWindowElementList Elements(Window);
		FHittestGrid Grid;
		const FPaintArgs Args(&Window.Get(), Grid, FVector2D::ZeroVector, 0.0, 0.f);
		const FGeometry Geometry = FGeometry::MakeRoot(Size, FSlateLayoutTransform(LayoutScale));
		const FSlateRect Culling(0.f, 0.f, FMath::Max(1.f, Size.X * LayoutScale), FMath::Max(1.f, Size.Y * LayoutScale));
		const FWidgetStyle Style;

		Widget->OnPaint(Args, Geometry, Culling, Elements, 0, Style, true);

		const FSlateDrawElementMap& Map = Elements.GetUncachedDrawElements();
		FPaintCount Count;
		for (const FSlateLineElement& Line : Map.Get<(uint8)EElementType::ET_Line>())
		{
			++Count.Lines;
			if (!SMedXRVectorArt::IsDrawablePolyline(Line.GetPoints()))
			{
				++Count.Degenerate; // zero-length line -> zero-index render batch (RHI assert)
			}
		}
		for (const FSlateCustomVertsElement& Verts : Map.Get<(uint8)EElementType::ET_CustomVerts>())
		{
			++Count.CustomVerts;
			if (Verts.Indices.Num() == 0 || Verts.Vertices.Num() < 3)
			{
				++Count.Degenerate;
			}
		}
		return Count;
	}

	bool HasFill(const FMedXRVectorArt& Art)
	{
		return Art.Elements.ContainsByPredicate([](const FMedXRVectorElement& E) { return E.bFill && E.Points.Num() >= 3; });
	}

	bool HasStroke(const FMedXRVectorArt& Art)
	{
		return Art.Elements.ContainsByPredicate([](const FMedXRVectorElement& E) { return !E.bFill && E.Points.Num() >= 1; });
	}

	/** Art covering every OnPaint branch: open, closed, closed + dashed, filled, single-point and empty elements. */
	FMedXRVectorArt MakeEdgeCaseArt()
	{
		FMedXRVectorArt Art;
		Art.AddPath(TEXT("M4 4 L20 4 L20 20 Z"));                        // closed stroke
		Art.AddPath(TEXT("M2 12 H22"));                                 // open stroke
		Art.AddCircle(FVector2f(12.f, 12.f), 8.f, false, true, 2.f, 2.f); // closed, dashed, accent
		Art.AddRoundRect(FVector2f(6.f, 6.f), FVector2f(12.f, 12.f), 3.f); // filled
		Art.AddPath(TEXT("M12 12 v.01"));                               // zero-length -> dot
		FMedXRVectorElement& Single = Art.Elements.AddDefaulted_GetRef();
		Single.Points = { FVector2f(3.f, 3.f) };
		Single.bClosed = true;                                          // one point, closed
		FMedXRVectorElement& Empty = Art.Elements.AddDefaulted_GetRef();
		Empty.bClosed = true;                                           // no points at all
		FMedXRVectorElement& TwoFill = Art.Elements.AddDefaulted_GetRef();
		TwoFill.Points = { FVector2f(1.f, 1.f), FVector2f(2.f, 2.f) };
		TwoFill.bFill = true;                                           // fill with too few points
		return Art;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPaintAllIconsTest, "MedXR.UI.VectorArt.PaintAllIcons", MedXRVectorArtPaintTests::Flags)
bool FMedXRPaintAllIconsTest::RunTest(const FString&)
{
	using namespace MedXRVectorArtPaintTests;

	if (!FSlateApplication::IsInitialized())
	{
		AddWarning(TEXT("Slate is not initialized; fills are skipped by PaintConvexFill, strokes are still painted."));
	}
	const bool bCanFill = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer() != nullptr;

	const TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(FVector2D(512.0, 512.0));

	// Normal sizes (icon, card art, non-square, layout-scaled) must draw; degenerate ones must only not assert.
	struct FCase { FVector2D Size; float Scale; bool bExpectDraw; };
	const FCase Cases[] = {
		{ FVector2D(24.0, 24.0), 1.f, true },
		{ FVector2D(64.0, 64.0), 0.75f, true },
		{ FVector2D(320.0, 120.0), 1.f, true },
		{ FVector2D(1.0, 1.0), 1.f, false },
		{ FVector2D(0.0, 0.0), 1.f, false },
		{ FVector2D(0.0, 24.0), 1.f, false },
	};

	auto Check = [&](const FString& Name, const FMedXRVectorArt& Art)
	{
		for (const FCase& C : Cases)
		{
			const FPaintCount Count = Paint(Window, Art, C.Size, C.Scale);
			const FString Where = FString::Printf(TEXT("%s at %gx%g (scale %g)"), *Name, C.Size.X, C.Size.Y, C.Scale);
			TestEqual(FString::Printf(TEXT("%s emits no empty draw elements"), *Where), Count.Degenerate, 0);
			if (!C.bExpectDraw)
			{
				continue;
			}
			if (HasStroke(Art))
			{
				TestTrue(FString::Printf(TEXT("%s draws lines"), *Where), Count.Lines > 0);
			}
			if (HasFill(Art) && bCanFill)
			{
				TestTrue(FString::Printf(TEXT("%s draws fills"), *Where), Count.CustomVerts > 0);
			}
		}
	};

	const UEnum* IconEnum = StaticEnum<EMedXRIcon>();
	int32 Painted = 0;
	for (int32 Index = 0; Index < IconEnum->NumEnums() - 1; ++Index) // last entry is _MAX
	{
		const EMedXRIcon Icon = static_cast<EMedXRIcon>(IconEnum->GetValueByIndex(Index));
		Check(IconEnum->GetNameStringByIndex(Index), MedXRVectorArt::Icon(Icon)); // None paints nothing, safely
		++Painted;
	}
	TestEqual(TEXT("every icon painted"), Painted, IconEnum->NumEnums() - 1);

	const UEnum* ArtEnum = StaticEnum<EMedXRModuleArt>();
	for (int32 Index = 0; Index < ArtEnum->NumEnums() - 1; ++Index)
	{
		const EMedXRModuleArt ModuleArt = static_cast<EMedXRModuleArt>(ArtEnum->GetValueByIndex(Index));
		Check(FString(TEXT("ModuleArt.")) + ArtEnum->GetNameStringByIndex(Index), MedXRVectorArt::ModuleArt(ModuleArt));
	}

	Check(TEXT("BoneShapes"), MedXRVectorArt::BoneShapes());

	// Every branch, including closed paths with 0 and 1 points and a dashed closed circle.
	const FMedXRVectorArt EdgeCases = MakeEdgeCaseArt();
	Check(TEXT("EdgeCases"), EdgeCases);
	FMedXRVectorArt DashedCircle;
	DashedCircle.AddCircle(FVector2f(12.f, 12.f), 8.f, false, false, 2.f, 2.f); // ~50 units around -> ~12 dashes
	FMedXRVectorArt SolidCircle;
	SolidCircle.AddCircle(FVector2f(12.f, 12.f), 8.f);
	TestEqual(TEXT("solid closed circle is one line element"), Paint(Window, SolidCircle, FVector2D(96.0, 96.0)).Lines, 1);
	TestTrue(TEXT("dashed closed circle splits into dashes"), Paint(Window, DashedCircle, FVector2D(96.0, 96.0)).Lines >= 8);

	// Degenerate view boxes: early-out, no draw.
	FMedXRVectorArt ZeroView = EdgeCases;
	ZeroView.ViewSize = FVector2f::ZeroVector;
	TestEqual(TEXT("zero view box draws nothing"), Paint(Window, ZeroView, FVector2D(24.0, 24.0)).Lines, 0);
	TestEqual(TEXT("empty art draws nothing"), Paint(Window, FMedXRVectorArt(), FVector2D(24.0, 24.0)).Lines, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
