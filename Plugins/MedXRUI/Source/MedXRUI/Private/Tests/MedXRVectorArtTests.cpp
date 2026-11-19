#include "Misc/AutomationTest.h"
#include "Style/MedXRVectorArt.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MedXRVectorArtTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr float Tol = 1e-4f;

	struct FParsed
	{
		bool bOk = false;
		TArray<TArray<FVector2f>> Subpaths;
		TArray<bool> Closed;
	};

	FParsed Parse(const TCHAR* D)
	{
		FParsed P;
		P.bOk = MedXRVectorArt::ParsePath(D, P.Subpaths, P.Closed);
		return P;
	}

	/** Checks a parsed subpath against the expected points, reporting the first mismatch. */
	void ExpectPoints(FAutomationTestBase& Test, const TCHAR* What, const TArray<FVector2f>& Got, std::initializer_list<FVector2f> Want)
	{
		if (!Test.TestEqual(FString::Printf(TEXT("%s: point count"), What), Got.Num(), (int32)Want.size()))
		{
			return;
		}
		int32 K = 0;
		for (const FVector2f& W : Want)
		{
			if (!Got[K].Equals(W, Tol))
			{
				Test.AddError(FString::Printf(TEXT("%s: point %d is (%g, %g), expected (%g, %g)"), What, K, Got[K].X, Got[K].Y, W.X, W.Y));
				return;
			}
			++K;
		}
	}
}

// M L H V Z, absolute and relative, produce the same polyline; Z closes and returns the pen to the subpath start.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPathLinesTest, "MedXR.UI.VectorArt.LinesAbsoluteAndRelative", MedXRVectorArtTests::Flags)
bool FMedXRPathLinesTest::RunTest(const FString&)
{
	using namespace MedXRVectorArtTests;

	const FParsed Abs = Parse(TEXT("M1 2L4 6H10V0Z"));
	TestTrue(TEXT("absolute parses"), Abs.bOk);
	if (TestEqual(TEXT("absolute: one subpath"), Abs.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("absolute"), Abs.Subpaths[0], { {1, 2}, {4, 6}, {10, 6}, {10, 0} });
		TestTrue(TEXT("absolute: Z closes"), Abs.Closed[0]);
	}

	const FParsed Rel = Parse(TEXT("m1 2l3 4h6v-6z"));
	TestTrue(TEXT("relative parses"), Rel.bOk);
	if (TestEqual(TEXT("relative: one subpath"), Rel.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("relative"), Rel.Subpaths[0], { {1, 2}, {4, 6}, {10, 6}, {10, 0} });
		TestTrue(TEXT("relative: z closes"), Rel.Closed[0]);
	}

	// After z the pen is back at the subpath start (1,2), so the next relative m is measured from there.
	const FParsed AfterZ = Parse(TEXT("m1 2l3 4z m1 1 l1 0"));
	TestTrue(TEXT("after-z parses"), AfterZ.bOk);
	if (TestEqual(TEXT("after-z: two subpaths"), AfterZ.Subpaths.Num(), 2))
	{
		ExpectPoints(*this, TEXT("after-z second"), AfterZ.Subpaths[1], { {2, 3}, {3, 3} });
		TestFalse(TEXT("after-z: second subpath open"), AfterZ.Closed[1]);
	}

	// Separate M commands start separate subpaths (the Cross icon).
	const FParsed Cross = Parse(TEXT("M6 6l12 12M18 6L6 18"));
	if (TestEqual(TEXT("cross: two subpaths"), Cross.Subpaths.Num(), 2))
	{
		ExpectPoints(*this, TEXT("cross first"), Cross.Subpaths[0], { {6, 6}, {18, 18} });
		ExpectPoints(*this, TEXT("cross second"), Cross.Subpaths[1], { {18, 6}, {6, 18} });
	}
	return true;
}

// Implicit repeats: pairs after M are line-tos; H/V/L/A keep repeating; numbers may be packed ("1-1.5.5").
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPathImplicitTest, "MedXR.UI.VectorArt.ImplicitRepeatedCommands", MedXRVectorArtTests::Flags)
bool FMedXRPathImplicitTest::RunTest(const FString&)
{
	using namespace MedXRVectorArtTests;

	const FParsed MImplicit = Parse(TEXT("M0 0 1 1 2 0"));
	TestTrue(TEXT("M implicit parses"), MImplicit.bOk);
	if (TestEqual(TEXT("M implicit: one subpath"), MImplicit.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("M implicit"), MImplicit.Subpaths[0], { {0, 0}, {1, 1}, {2, 0} });
	}

	const FParsed MRelImplicit = Parse(TEXT("m1 1 1 0 0 1"));
	if (TestEqual(TEXT("m implicit: one subpath"), MRelImplicit.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("m implicit (relative line-tos)"), MRelImplicit.Subpaths[0], { {1, 1}, {2, 1}, {2, 2} });
	}

	const FParsed H = Parse(TEXT("M0 0h1 1 1"));
	if (TestEqual(TEXT("h implicit: one subpath"), H.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("h implicit"), H.Subpaths[0], { {0, 0}, {1, 0}, {2, 0}, {3, 0} });
	}

	const FParsed V = Parse(TEXT("M0 0V2 5"));
	if (TestEqual(TEXT("V implicit: one subpath"), V.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("V implicit"), V.Subpaths[0], { {0, 0}, {0, 2}, {0, 5} });
	}

	const FParsed Packed = Parse(TEXT("M0 0l1-1.5.5.5"));
	TestTrue(TEXT("packed numbers parse"), Packed.bOk);
	if (TestEqual(TEXT("packed: one subpath"), Packed.Subpaths.Num(), 1))
	{
		ExpectPoints(*this, TEXT("packed numbers"), Packed.Subpaths[0], { {0, 0}, {1, -1.5f}, {1.5f, -1.f} });
	}

	// Repeated arc parameters with no second 'a'.
	const FParsed Arcs = Parse(TEXT("M0 0a1 1 0 0 1 2 0 1 1 0 0 1 2 0"));
	TestTrue(TEXT("implicit arc parses"), Arcs.bOk);
	if (TestEqual(TEXT("implicit arc: one subpath"), Arcs.Subpaths.Num(), 1))
	{
		TestTrue(TEXT("implicit arc ends at (4,0)"), Arcs.Subpaths[0].Last().Equals(FVector2f(4.f, 0.f), Tol));
	}

	// Malformed input is rejected.
	TestFalse(TEXT("numbers before any command"), Parse(TEXT("10 10")).bOk);
	TestFalse(TEXT("numbers after Z"), Parse(TEXT("M0 0L1 1Z2 2")).bOk);
	TestFalse(TEXT("unsupported curve"), Parse(TEXT("M0 0C1 1 2 2 3 3")).bOk);
	TestFalse(TEXT("missing coordinate"), Parse(TEXT("M0 0L1")).bOk);
	return true;
}

// Arcs with packed flags ("013 0" = large 0, sweep 1, x 3, y 0) tessellate onto the circle and end exactly.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPathArcTest, "MedXR.UI.VectorArt.ArcPackedFlags", MedXRVectorArtTests::Flags)
bool FMedXRPathArcTest::RunTest(const FString&)
{
	using namespace MedXRVectorArtTests;

	const FParsed P = Parse(TEXT("M0 0a1.5 1.5 0 013 0"));
	TestTrue(TEXT("packed-flag arc parses"), P.bOk);
	if (!TestEqual(TEXT("one subpath"), P.Subpaths.Num(), 1))
	{
		return true;
	}
	const TArray<FVector2f>& Pts = P.Subpaths[0];
	TestTrue(TEXT("arc is tessellated"), Pts.Num() > 4);
	TestTrue(TEXT("starts at (0,0)"), Pts[0].Equals(FVector2f(0.f, 0.f), Tol));
	TestTrue(TEXT("ends exactly at (3,0)"), Pts.Last().Equals(FVector2f(3.f, 0.f), Tol));

	const FVector2f Center(1.5f, 0.f);
	float MinY = TNumericLimits<float>::Max();
	for (const FVector2f& Pt : Pts)
	{
		if (!FMath::IsNearlyEqual(FVector2f::Distance(Pt, Center), 1.5f, 1e-3f))
		{
			AddError(FString::Printf(TEXT("point (%g, %g) is off the r=1.5 circle"), Pt.X, Pt.Y));
			break;
		}
		MinY = FMath::Min(MinY, Pt.Y);
	}
	// Sweep 1 in y-down space bulges toward -Y: the Hand icon's fingertips point up.
	TestTrue(TEXT("sweep=1 bulges to -Y"), FMath::IsNearlyEqual(MinY, -1.5f, 1e-2f));

	// Same arc with sweep 0 bulges the other way.
	const FParsed P0 = Parse(TEXT("M0 0a1.5 1.5 0 003 0"));
	if (TestEqual(TEXT("sweep 0: one subpath"), P0.Subpaths.Num(), 1))
	{
		float MaxY = -TNumericLimits<float>::Max();
		for (const FVector2f& Pt : P0.Subpaths[0])
		{
			MaxY = FMath::Max(MaxY, Pt.Y);
		}
		TestTrue(TEXT("sweep=0 bulges to +Y"), FMath::IsNearlyEqual(MaxY, 1.5f, 1e-2f));
	}

	// The full Hand icon path (packed flags, relative moves, "h-.5") parses.
	TestTrue(TEXT("hand icon path parses"), Parse(TEXT("M8 13V6.5a1.5 1.5 0 013 0V12m0-6.5a1.5 1.5 0 013 0V12m0-4.5a1.5 1.5 0 013 0V15a6 6 0 01-6 6h-.5a6 6 0 01-5-2.7L4 15.5a1.5 1.5 0 012.5-1.7L8 15.5")).bOk);
	return true;
}

// A zero-length stroke ("v.01") becomes a filled round dot of the stroke's diameter, like an SVG round cap.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPathDotTest, "MedXR.UI.VectorArt.ZeroLengthSegmentBecomesDot", MedXRVectorArtTests::Flags)
bool FMedXRPathDotTest::RunTest(const FString&)
{
	FMedXRVectorArt A;
	TestTrue(TEXT("path adds"), A.AddPath(TEXT("M12 10v4.5M12 17.5v.01")));
	if (!TestEqual(TEXT("two elements"), A.Elements.Num(), 2))
	{
		return true;
	}

	const FMedXRVectorElement& Line = A.Elements[0];
	TestFalse(TEXT("line is a stroke"), Line.bFill);
	TestEqual(TEXT("line keeps its two points"), Line.Points.Num(), 2);

	const FMedXRVectorElement& Dot = A.Elements[1];
	TestTrue(TEXT("dot is filled"), Dot.bFill);
	TestTrue(TEXT("dot is closed"), Dot.bClosed);
	TestTrue(TEXT("dot is a polygon"), Dot.Points.Num() >= 8);
	FVector2f Sum = FVector2f::ZeroVector;
	for (const FVector2f& Pt : Dot.Points)
	{
		Sum += Pt;
		if (!FMath::IsNearlyEqual(FVector2f::Distance(Pt, FVector2f(12.f, 17.5f)), A.StrokeWidth * 0.5f, 1e-3f))
		{
			AddError(TEXT("dot radius is not half the stroke width"));
			break;
		}
	}
	TestTrue(TEXT("dot centred on the segment"), (Sum / (float)Dot.Points.Num()).Equals(FVector2f(12.f, 17.5f), 1e-3f));

	// Accent passes through to the dot; filled paths never turn into dots.
	FMedXRVectorArt B;
	B.AddPath(TEXT("M1 1v.01"), false, true);
	if (TestEqual(TEXT("accent dot: one element"), B.Elements.Num(), 1))
	{
		TestTrue(TEXT("accent dot keeps accent"), B.Elements[0].bAccent);
	}
	FMedXRVectorArt C;
	C.AddPath(TEXT("M1 1v.01"), true);
	if (TestEqual(TEXT("filled: one element"), C.Elements.Num(), 1))
	{
		TestEqual(TEXT("filled zero-length path is not a dot"), C.Elements[0].Points.Num(), 2);
	}

	// A path that fails to parse adds nothing.
	FMedXRVectorArt Bad;
	AddExpectedMessagePlain(TEXT("could not parse path"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	TestFalse(TEXT("bad path rejected"), Bad.AddPath(TEXT("M0 0C1 1 2 2 3 3")));
	TestTrue(TEXT("bad path adds nothing"), Bad.IsEmpty());
	return true;
}

// Every icon (and each module art) has art; None has none; no element is degenerate.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRIconArtTest, "MedXR.UI.VectorArt.EveryIconHasArt", MedXRVectorArtTests::Flags)
bool FMedXRIconArtTest::RunTest(const FString&)
{
	const UEnum* Enum = StaticEnum<EMedXRIcon>();
	TestTrue(TEXT("None is empty"), MedXRVectorArt::Icon(EMedXRIcon::None).IsEmpty());

	int32 Checked = 0;
	for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index) // last entry is _MAX
	{
		const EMedXRIcon Icon = static_cast<EMedXRIcon>(Enum->GetValueByIndex(Index));
		if (Icon == EMedXRIcon::None)
		{
			continue;
		}
		const FString Name = Enum->GetNameStringByIndex(Index);
		const FMedXRVectorArt& Art = MedXRVectorArt::Icon(Icon);
		TestFalse(FString::Printf(TEXT("%s has art"), *Name), Art.IsEmpty());
		for (const FMedXRVectorElement& E : Art.Elements)
		{
			if (E.Points.Num() < 2)
			{
				AddError(FString::Printf(TEXT("%s has an element with %d points"), *Name, E.Points.Num()));
			}
			for (const FVector2f& Pt : E.Points)
			{
				if (!FMath::IsFinite(Pt.X) || !FMath::IsFinite(Pt.Y))
				{
					AddError(FString::Printf(TEXT("%s has a non-finite point"), *Name));
					break;
				}
			}
		}
		++Checked;
	}
	TestTrue(TEXT("icons were enumerated"), Checked >= 12);

	TestFalse(TEXT("anatomy module art"), MedXRVectorArt::ModuleArt(EMedXRModuleArt::Anatomy).IsEmpty());
	TestFalse(TEXT("ventilator module art"), MedXRVectorArt::ModuleArt(EMedXRModuleArt::Ventilator).IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
