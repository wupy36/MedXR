#include "AnatomyGuideViewModel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "UObject/Package.h"

namespace AnatomyGuideTests
{
	/** No assembly: Apply() is driven directly, so no world is needed. */
	UAnatomyGuideViewModel* MakeGuide()
	{
		return NewObject<UAnatomyGuideViewModel>(GetTransientPackage());
	}

	FAnatomyGuideInput MakeInput(EMedXRTrainingMode Mode)
	{
		FAnatomyGuideInput In;
		In.ModuleName = FText::FromString(TEXT("Spine"));
		In.Mode = Mode;
		In.PartCount = 5;
		In.PlacedCount = 2;
		In.NextLabel = FText::FromString(TEXT("L3 vertebra"));
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyGuideSnapMappingTest, "MedXR.Anatomy.Guide.SnapStateMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyGuideSnapMappingTest::RunTest(const FString&)
{
	using G = UAnatomyGuideViewModel;
	TestEqual(TEXT("Ghost"), G::MapSnapState(EAnatomySnapState::Ghost), EMedXRSnapState::Ghost);
	TestEqual(TEXT("Held"), G::MapSnapState(EAnatomySnapState::Held), EMedXRSnapState::Held);
	TestEqual(TEXT("Near"), G::MapSnapState(EAnatomySnapState::Near), EMedXRSnapState::Near);
	TestEqual(TEXT("Placed"), G::MapSnapState(EAnatomySnapState::Placed), EMedXRSnapState::Placed);
	TestEqual(TEXT("Wrong"), G::MapSnapState(EAnatomySnapState::Wrong), EMedXRSnapState::Wrong);

	TestEqual(TEXT("distance hint rounds to whole cm"), G::FormatSnapHint(EAnatomySnapState::Near, 3.4f).ToString(), FString(TEXT("3 cm from target")));
	TestTrue(TEXT("no distance, no hint"), G::FormatSnapHint(EAnatomySnapState::Held, -1.f).IsEmpty());
	TestFalse(TEXT("wrong has a retry hint"), G::FormatSnapHint(EAnatomySnapState::Wrong, 2.f).IsEmpty());
	TestTrue(TEXT("placed has no hint"), G::FormatSnapHint(EAnatomySnapState::Placed, 0.f).IsEmpty());
	TestEqual(TEXT("elapsed m:ss"), G::FormatElapsed(125.4f).ToString(), FString(TEXT("2:05")));

	UAnatomyGuideViewModel* Guide = AnatomyGuideTests::MakeGuide();
	FAnatomyGuideInput In = AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Learn);

	Guide->Apply(In);
	TestFalse(TEXT("no part in hand: SnapStatus hidden"), Guide->GetSnap()->GetbVisible());

	In.bHasFocus = true;
	In.FocusState = EAnatomySnapState::Near;
	In.FocusLabel = FText::FromString(TEXT("L3 vertebra"));
	In.FocusDistanceCm = 3.f;
	Guide->Apply(In);
	TestTrue(TEXT("part in hand: SnapStatus shown"), Guide->GetSnap()->GetbVisible());
	TestEqual(TEXT("state mapped"), Guide->GetSnap()->GetState(), EMedXRSnapState::Near);
	TestEqual(TEXT("part label"), Guide->GetSnap()->GetPartLabel().ToString(), FString(TEXT("L3 vertebra")));
	TestEqual(TEXT("distance hint"), Guide->GetSnap()->GetHint().ToString(), FString(TEXT("3 cm from target")));

	In.FocusState = EAnatomySnapState::Ghost;
	Guide->Apply(In);
	TestFalse(TEXT("put down: SnapStatus hidden"), Guide->GetSnap()->GetbVisible());

	In.Mode = EMedXRTrainingMode::Assess;
	In.FocusState = EAnatomySnapState::Near;
	Guide->Apply(In);
	TestEqual(TEXT("Assess: Near reads as Held"), Guide->GetSnap()->GetState(), EMedXRSnapState::Held);
	TestTrue(TEXT("Assess: no distance hint"), Guide->GetSnap()->GetHint().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyGuideModeTest, "MedXR.Anatomy.Guide.ModeHintAndBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyGuideModeTest::RunTest(const FString&)
{
	UAnatomyGuideViewModel* Guide = AnatomyGuideTests::MakeGuide();
	UMedXRStepViewModel* Step = Guide->GetStep();

	// Learn: full card.
	Guide->Apply(AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Learn));
	TestEqual(TEXT("title names the part"), Step->GetTitle().ToString(), FString(TEXT("Place the L3 vertebra")));
	TestEqual(TEXT("step is placed + 1"), Step->GetStep(), 3);
	TestEqual(TEXT("total is the part count"), Step->GetTotal(), 5);
	TestFalse(TEXT("Learn: body shown"), Step->GetBody().IsEmpty());
	TestTrue(TEXT("Learn: no hint button"), Step->GetSecondaryLabel().IsEmpty());
	TestTrue(TEXT("Learn: no primary"), Step->GetPrimaryLabel().IsEmpty());
	TestTrue(TEXT("panel visible"), Guide->GetbVisible());

	// Practice: body behind the Hint button, shown while the hint lasts.
	FAnatomyGuideInput Practice = AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Practice);
	Guide->Apply(Practice);
	TestTrue(TEXT("Practice: body hidden"), Step->GetBody().IsEmpty());
	TestEqual(TEXT("Practice: Hint button"), Step->GetSecondaryLabel().ToString(), FString(TEXT("Hint")));
	Practice.bHintActive = true;
	Guide->Apply(Practice);
	TestFalse(TEXT("Practice + hint: body shown"), Step->GetBody().IsEmpty());
	Practice.bHintActive = false;
	Guide->Apply(Practice);
	TestTrue(TEXT("Practice, hint over: body hidden again"), Step->GetBody().IsEmpty());

	// Assess: title only.
	Guide->Apply(AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Assess));
	TestTrue(TEXT("Assess: body hidden"), Step->GetBody().IsEmpty());
	TestTrue(TEXT("Assess: no hint button"), Step->GetSecondaryLabel().IsEmpty());
	TestFalse(TEXT("Assess: title still shown"), Step->GetTitle().IsEmpty());

	// Complete: results step in any mode.
	FAnatomyGuideInput Done = AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Assess);
	Done.PlacedCount = 5;
	Done.bComplete = true;
	Done.Results.ElapsedSeconds = 75.f;
	Done.Results.Misses = 2;
	Done.Results.Mode = EMedXRTrainingMode::Assess;
	Guide->Apply(Done);
	TestTrue(TEXT("showing results"), Guide->IsShowingResults());
	TestEqual(TEXT("results on the last step"), Step->GetStep(), 5);
	TestEqual(TEXT("primary returns to hub"), Step->GetPrimaryLabel().ToString(), FString(TEXT("Return to hub")));
	TestEqual(TEXT("secondary restarts"), Step->GetSecondaryLabel().ToString(), FString(TEXT("Restart")));
	TestTrue(TEXT("body has the time"), Step->GetBody().ToString().Contains(TEXT("1:15")));
	TestTrue(TEXT("body has the misses"), Step->GetBody().ToString().Contains(TEXT("Misses 2")));
	TestFalse(TEXT("results: SnapStatus hidden"), Guide->GetSnap()->GetbVisible());

	// Unknown next part (all mesh-less or none left).
	FAnatomyGuideInput NoLabel = AnatomyGuideTests::MakeInput(EMedXRTrainingMode::Learn);
	NoLabel.NextLabel = FText::GetEmpty();
	Guide->Apply(NoLabel);
	TestEqual(TEXT("fallback title"), Step->GetTitle().ToString(), FString(TEXT("Place the next part")));
	TestFalse(TEXT("left results"), Guide->IsShowingResults());
	return true;
}

#endif
