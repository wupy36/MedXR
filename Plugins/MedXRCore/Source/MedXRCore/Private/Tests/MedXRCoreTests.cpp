#include "Math/MedXROneEuroFilter.h"
#include "Math/MedXRSnapMath.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MedXRCoreTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRSnapToleranceEdgeTest, "MedXR.Core.Snap.ToleranceEdges", MedXRCoreTests::Flags)
bool FMedXRSnapToleranceEdgeTest::RunTest(const FString&)
{
	const FTransform Root = FTransform::Identity;
	const FTransform Target(FQuat::Identity, FVector(10, 0, 0));

	// 2.9 mm off: inside a 3 mm tolerance.
	FMedXRSnapResult In = MedXRSnapMath::Evaluate(FTransform(FQuat::Identity, FVector(10.29, 0, 0)), Root, Target, 3.f, 8.f);
	TestTrue(TEXT("2.9 mm passes 3 mm tolerance"), In.bWithinTolerance);
	TestNearlyEqual(TEXT("pos err mm"), In.PosErrMm, 2.9f, 0.01f);

	// 3.1 mm off: outside.
	FMedXRSnapResult Out = MedXRSnapMath::Evaluate(FTransform(FQuat::Identity, FVector(10.31, 0, 0)), Root, Target, 3.f, 8.f);
	TestFalse(TEXT("3.1 mm fails 3 mm tolerance"), Out.bWithinTolerance);

	// Rotation: 7.9 deg passes, 8.1 deg fails.
	const FQuat Rot79(FVector::UpVector, FMath::DegreesToRadians(7.9f));
	const FQuat Rot81(FVector::UpVector, FMath::DegreesToRadians(8.1f));
	TestTrue(TEXT("7.9 deg passes"), MedXRSnapMath::Evaluate(FTransform(Rot79, FVector(10, 0, 0)), Root, Target, 3.f, 8.f).bWithinTolerance);
	TestFalse(TEXT("8.1 deg fails"), MedXRSnapMath::Evaluate(FTransform(Rot81, FVector(10, 0, 0)), Root, Target, 3.f, 8.f).bWithinTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRSnapScaledAssemblyTest, "MedXR.Core.Snap.ScaledAssemblyKeepsMillimetres", MedXRCoreTests::Flags)
bool FMedXRSnapScaledAssemblyTest::RunTest(const FString&)
{
	// User has scaled and moved the assembly. 5 mm of world offset at 2x scale is 2.5 mm in model space.
	const FTransform Root(FQuat(FVector::UpVector, 0.7), FVector(100, -50, 80), FVector(2.0));
	const FTransform Target(FQuat::Identity, FVector(4, 3, 1));
	const FTransform TargetWorld = Target * Root;
	const FVector WorldOffset = FVector(0.5, 0, 0); // 5 mm in world
	const FTransform Part(TargetWorld.GetRotation(), TargetWorld.GetLocation() + WorldOffset, TargetWorld.GetScale3D());

	const FMedXRSnapResult R = MedXRSnapMath::Evaluate(Part, Root, Target, 3.f, 8.f);
	TestNearlyEqual(TEXT("error measured in model space"), R.PosErrMm, 2.5f, 0.01f);
	TestTrue(TEXT("passes 3 mm in model space"), R.bWithinTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXROneEuroStillTest, "MedXR.Core.OneEuro.ReducesJitterAtRest", MedXRCoreTests::Flags)
bool FMedXROneEuroStillTest::RunTest(const FString&)
{
	FMedXROneEuroVec F;
	FRandomStream Rng(1234);
	const float Dt = 1.f / 72.f;
	double RawVar = 0.0, FiltVar = 0.0;
	const int32 N = 720;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector Noise(Rng.FRandRange(-0.1f, 0.1f), Rng.FRandRange(-0.1f, 0.1f), Rng.FRandRange(-0.1f, 0.1f)); // +/-1 mm jitter
		const FVector Out = F.Filter(Noise, Dt);
		if (i > 72)
		{
			RawVar += Noise.SizeSquared();
			FiltVar += Out.SizeSquared();
		}
	}
	TestTrue(TEXT("filtered jitter is under a quarter of raw jitter"), FiltVar < RawVar * 0.25);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXROneEuroTrackingTest, "MedXR.Core.OneEuro.TracksFastMotion", MedXRCoreTests::Flags)
bool FMedXROneEuroTrackingTest::RunTest(const FString&)
{
	// The speed term is what separates One Euro from a plain low-pass: at speed it must lag much less.
	auto LagAt50cmPerSecond = [](float Beta)
	{
		FMedXROneEuroVec F;
		F.Beta = Beta;
		const float Dt = 1.f / 72.f;
		FVector Out = FVector::ZeroVector;
		for (int32 i = 0; i <= 72; ++i)
		{
			Out = F.Filter(FVector(i * Dt * 50.f, 0, 0), Dt);
		}
		return FMath::Abs(Out.X - 50.0);
	};

	const double LagLowPass = LagAt50cmPerSecond(0.f);
	const double LagOneEuro = LagAt50cmPerSecond(0.02f);
	AddInfo(FString::Printf(TEXT("lag: low-pass %.2f cm, one-euro %.2f cm"), LagLowPass, LagOneEuro));
	TestTrue(TEXT("one-euro lags at most 60% of a plain low-pass at 50 cm/s"), LagOneEuro < LagLowPass * 0.6);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
