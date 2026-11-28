#include "AnatomyAssemblyTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "AnatomyAssemblyActor.h"
#include "AnatomyAssemblyDefinition.h"
#include "AnatomyClipPlaneActor.h"
#include "AnatomyPartActor.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Interaction/MedXRGrabbableComponent.h"

using AnatomySnap::FTracker;

static constexpr float NearCm = 9.f;
static constexpr double WrongS = 1.5;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomySnapTransitionsTest, "MedXR.Anatomy.SnapState.Transitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomySnapTransitionsTest::RunTest(const FString&)
{
	FTracker T;
	TestEqual(TEXT("starts as Ghost"), T.State, EAnatomySnapState::Ghost);
	TestFalse(TEXT("idle part needs no tick"), T.NeedsUpdate());

	TestTrue(TEXT("grab changes state"), T.Grab());
	TestEqual(TEXT("grab -> Held"), T.State, EAnatomySnapState::Held);
	TestTrue(TEXT("held part ticks"), T.NeedsUpdate());
	TestFalse(TEXT("second hand: no change"), T.Grab());

	TestTrue(TEXT("snapped release changes state"), T.Release(true, false, 0.0, WrongS));
	TestEqual(TEXT("snapped -> Placed"), T.State, EAnatomySnapState::Placed);
	TestFalse(TEXT("placed part needs no tick"), T.NeedsUpdate());

	FTracker Dropped;
	Dropped.Grab();
	Dropped.Release(false, false, 0.0, WrongS);
	TestEqual(TEXT("set down away from target -> Ghost"), Dropped.State, EAnatomySnapState::Ghost);

	FTracker Restored;
	TestTrue(TEXT("restore changes state"), Restored.ForcePlaced());
	TestEqual(TEXT("restore -> Placed"), Restored.State, EAnatomySnapState::Placed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomySnapNearTest, "MedXR.Anatomy.SnapState.NearInsideRadius",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomySnapNearTest::RunTest(const FString&)
{
	TestTrue(TEXT("on the radius is near"), AnatomySnap::IsNear(9.f, NearCm));
	TestFalse(TEXT("outside is not near"), AnatomySnap::IsNear(9.01f, NearCm));

	FTracker T;
	T.Grab();
	TestFalse(TEXT("far: stays Held"), T.Update(0.0, 30.f, NearCm));
	TestEqual(TEXT("far -> Held"), T.State, EAnatomySnapState::Held);
	TestTrue(TEXT("entering radius changes state"), T.Update(0.1, 8.f, NearCm));
	TestEqual(TEXT("inside -> Near"), T.State, EAnatomySnapState::Near);
	TestFalse(TEXT("still inside: no change event"), T.Update(0.2, 2.f, NearCm));
	TestTrue(TEXT("leaving radius changes state"), T.Update(0.3, 12.f, NearCm));
	TestEqual(TEXT("outside again -> Held"), T.State, EAnatomySnapState::Held);

	FTracker Loose;
	Loose.Update(0.0, 1.f, NearCm);
	TestEqual(TEXT("a part that is not held is never Near"), Loose.State, EAnatomySnapState::Ghost);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomySnapWrongTest, "MedXR.Anatomy.SnapState.WrongTimeout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomySnapWrongTest::RunTest(const FString&)
{
	// Missed and left on the table: Wrong for 1.5 s, then Ghost.
	FTracker T;
	T.Grab();
	TestTrue(TEXT("miss changes state"), T.Release(false, true, 10.0, WrongS));
	TestEqual(TEXT("miss -> Wrong"), T.State, EAnatomySnapState::Wrong);
	TestTrue(TEXT("Wrong ticks until it expires"), T.NeedsUpdate());
	TestFalse(TEXT("before 1.5 s: still Wrong"), T.Update(11.49, 50.f, NearCm));
	TestTrue(TEXT("at 1.5 s: changes"), T.Update(11.5, 50.f, NearCm));
	TestEqual(TEXT("expired, not held -> Ghost"), T.State, EAnatomySnapState::Ghost);
	TestFalse(TEXT("then idle"), T.NeedsUpdate());

	// Missed and picked up again at once: Wrong holds its full time, then resolves to Held or Near.
	FTracker Regrab;
	Regrab.Grab();
	Regrab.Release(false, true, 0.0, WrongS);
	TestFalse(TEXT("regrab during Wrong: no change"), Regrab.Grab());
	TestEqual(TEXT("regrab keeps Wrong"), Regrab.State, EAnatomySnapState::Wrong);
	TestFalse(TEXT("near during Wrong: still Wrong"), Regrab.Update(1.0, 2.f, NearCm));
	Regrab.Update(1.6, 20.f, NearCm);
	TestEqual(TEXT("expired while held far -> Held"), Regrab.State, EAnatomySnapState::Held);

	FTracker RegrabNear;
	RegrabNear.Grab();
	RegrabNear.Release(false, true, 0.0, WrongS);
	RegrabNear.Grab();
	RegrabNear.Update(2.0, 3.f, NearCm);
	TestEqual(TEXT("expired while held near -> Near"), RegrabNear.State, EAnatomySnapState::Near);

	// Setting a part down during Wrong does not cut Wrong short.
	FTracker Drop;
	Drop.Grab();
	Drop.Release(false, true, 0.0, WrongS);
	Drop.Grab();
	TestFalse(TEXT("plain release during Wrong: no change"), Drop.Release(false, false, 0.5, WrongS));
	TestEqual(TEXT("still Wrong"), Drop.State, EAnatomySnapState::Wrong);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyGhostModeTest, "MedXR.Anatomy.Ghosts.VisibilityPerMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyGhostModeTest::RunTest(const FString&)
{
	using AnatomySnap::ShouldShowGhosts;
	const EMedXRTrainingMode Learn = EMedXRTrainingMode::Learn;
	const EMedXRTrainingMode Practice = EMedXRTrainingMode::Practice;
	const EMedXRTrainingMode Assess = EMedXRTrainingMode::Assess;

	TestTrue(TEXT("Learn, guides on: shown"), ShouldShowGhosts(Learn, true, false));
	TestFalse(TEXT("Learn, guides off: hidden"), ShouldShowGhosts(Learn, false, false));
	TestFalse(TEXT("Practice, no hint: hidden"), ShouldShowGhosts(Practice, true, false));
	TestTrue(TEXT("Practice, hint: shown"), ShouldShowGhosts(Practice, false, true));
	TestFalse(TEXT("Assess: hidden even with guides"), ShouldShowGhosts(Assess, true, false));
	TestFalse(TEXT("Assess: hidden even with a hint"), ShouldShowGhosts(Assess, true, true));

	AnatomySnap::FHintTimer Hint;
	TestFalse(TEXT("no hint at start"), Hint.IsActive(0.0));
	Hint.Show(100.0, 4.0);
	TestTrue(TEXT("hint active at once"), Hint.IsActive(100.0));
	TestTrue(TEXT("hint active just before 4 s"), Hint.IsActive(103.99));
	TestFalse(TEXT("hint over at 4 s"), Hint.IsActive(104.0));
	TestFalse(TEXT("Practice after the hint: hidden"), ShouldShowGhosts(Practice, true, Hint.IsActive(104.0)));
	Hint.Show(200.0, 4.0);
	Hint.Cancel();
	TestFalse(TEXT("cancelled hint is inactive"), Hint.IsActive(200.0));
	return true;
}

/** Drives a real assembly actor in a bare world through its part delegates (no BeginPlay, no subsystem: Learn mode). */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyMissCounterTest, "MedXR.Anatomy.Assembly.MissCounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyMissCounterTest::RunTest(const FString&)
{
	TestTrue(TEXT("failed release inside the radius is a miss"), AnatomySnap::IsMiss(false, 2.f, NearCm));
	TestFalse(TEXT("failed release far away is not a miss"), AnatomySnap::IsMiss(false, 40.f, NearCm));
	TestFalse(TEXT("a snap is not a miss"), AnatomySnap::IsMiss(true, 0.f, NearCm));

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("engine cube mesh"), Cube))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	// AActor::ProcessEvent drops UFUNCTION calls (so every dynamic-delegate handler) until the world's actors are
	// initialised. No World->BeginPlay(): the test drives Rebuild() itself, without the training subsystem or a pawn.
	World->InitializeActorsForPlay(FURL());

	UAnatomyAssemblyDefinition* Def = NewObject<UAnatomyAssemblyDefinition>();
	FAnatomyPartDef A;
	A.Mesh = Cube;
	A.Label = FText::FromString(TEXT("L1"));
	A.TargetRelative = FTransform(FVector(0, 0, 10));
	FAnatomyPartDef B = A;
	B.Label = FText::FromString(TEXT("L2"));
	B.TargetRelative = FTransform(FVector(0, 0, 20));
	Def->Parts = { A, B };

	AAnatomyAssemblyActor* Asm = World->SpawnActorDeferred<AAnatomyAssemblyActor>(AAnatomyAssemblyActor::StaticClass(), FTransform::Identity);
	Asm->Definition = Def;
	Asm->FinishSpawning(FTransform::Identity);
	Asm->Rebuild();

	TestEqual(TEXT("two parts"), Asm->GetPartCount(), 2);
	TestEqual(TEXT("label by index"), Asm->GetPartLabel(1).ToString(), FString(TEXT("L2")));
	TestTrue(TEXT("Learn by default: ghosts shown"), Asm->AreGhostsShown());

	// Parts rest on the tray (assembly at the origin, so assembly-local = world).
	const double TrayTop = AnatomyLayout::TrayTopZ(Asm->TrayOffset);
	if (const AAnatomyPartActor* First = Asm->GetPart(0))
	{
		TestEqual(TEXT("part bottom on the tray top"), First->GetMeshComponent()->Bounds.GetBox().Min.Z, TrayTop, 0.1);
	}

	// A clip plane at rest does not clip (it would hide the tray parts).
	if (const AAnatomyClipPlaneActor* Clip = World->SpawnActor<AAnatomyClipPlaneActor>(AAnatomyClipPlaneActor::StaticClass(), FTransform(FVector(0, 0, TrayTop + 1.0))))
	{
		TestFalse(TEXT("clip plane at rest is not clipping"), Clip->IsClipping());
	}

	AAnatomyPartActor* L1 = Asm->GetPart(0);
	AAnatomyPartActor* L2 = Asm->GetPart(1);
	if (TestNotNull(TEXT("part 0"), L1) && TestNotNull(TEXT("part 1"), L2))
	{
		UMedXRGrabbableComponent* G = L1->GetGrabbable();
		G->OnGrabbed.Broadcast(G, nullptr);
		TestTrue(TEXT("grabbed part is Held or Near"), Asm->GetPartSnapState(L1) == EAnatomySnapState::Held || Asm->GetPartSnapState(L1) == EAnatomySnapState::Near);
		TestTrue(TEXT("distance is measured"), Asm->GetPartDistanceToTarget(L1) > 0.f);

		// The grabbable reports a release and then the snap outcome; simulate both.
		G->OnReleased.Broadcast(G, nullptr);
		G->OnSnapEvaluated.Broadcast(G, false, 20.f, 3.f); // 2 cm off: a miss
		TestEqual(TEXT("one miss"), Asm->GetMissCount(), 1);
		TestEqual(TEXT("missed part is Wrong"), Asm->GetPartSnapState(L1), EAnatomySnapState::Wrong);

		G->OnGrabbed.Broadcast(G, nullptr);
		G->OnReleased.Broadcast(G, nullptr);
		G->OnSnapEvaluated.Broadcast(G, false, 400.f, 3.f); // 40 cm off: just set down
		TestEqual(TEXT("setting down far away is not a miss"), Asm->GetMissCount(), 1);

		G->SnapNow();
		TestEqual(TEXT("placed count"), Asm->GetPlacedCount(), 1);
		TestEqual(TEXT("placed state"), Asm->GetPartSnapState(L1), EAnatomySnapState::Placed);
		TestFalse(TEXT("not complete with one part left"), Asm->IsComplete());

		L2->GetGrabbable()->SnapNow();
		TestTrue(TEXT("complete"), Asm->IsComplete());
		const FAnatomyAssemblyResults R = Asm->GetResults();
		TestEqual(TEXT("results misses"), R.Misses, 1);
		TestEqual(TEXT("results mode"), R.Mode, EMedXRTrainingMode::Learn);
		TestEqual(TEXT("results parts"), R.PartCount, 2);
		TestEqual(TEXT("nothing restored"), R.RestoredCount, 0);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyLayoutTest, "MedXR.Anatomy.Layout.PartsRestOnTray",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyLayoutTest::RunTest(const FString&)
{
	using namespace AnatomyLayout;
	const FVector Offset(0.0, 45.0, -5.0);
	TestEqual(TEXT("tray top is 0.5 cm below the offset"), TrayTopZ(Offset), -5.5, 1e-6);
	TestEqual(TEXT("tray centre"), TrayCentre(Offset).Z, -6.5, 1e-6);

	const FBox Cube(FVector(-50.0), FVector(50.0));
	TestEqual(TEXT("centred cube, scale 0.1: pivot half-height above"), RestingPivotZ(Cube, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.1)), 10.0), 15.0, 1e-4);

	const FBox BasePivot(FVector(0.0), FVector(10.0, 10.0, 20.0));
	TestEqual(TEXT("pivot at the base: pivot on the surface"), RestingPivotZ(BasePivot, FTransform::Identity, 10.0), 10.0, 1e-4);

	const FBox Tall(FVector(-1.0, -1.0, -4.0), FVector(1.0, 1.0, 4.0));
	const FQuat OnItsSide(FVector::ForwardVector, UE_HALF_PI);
	TestEqual(TEXT("tall part laid on its side rests lower"), RestingPivotZ(Tall, FTransform(OnItsSide), 0.0), 1.0, 1e-4);
	TestEqual(TEXT("yaw does not change the height"), RestingPivotZ(Tall, FTransform(FQuat(FVector::UpVector, 0.6)), 0.0), 4.0, 1e-4);

	TestEqual(TEXT("no bounds: pivot on the surface"), RestingPivotZ(FBox(ForceInit), FTransform::Identity, 3.0), 3.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyTrayAlignTest, "MedXR.Anatomy.Layout.LongPartsLieAcrossTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyTrayAlignTest::RunTest(const FString&)
{
	using namespace AnatomyLayout;
	const FBox AlongY(FVector(-2.0, -27.0, -2.0), FVector(2.0, 27.0, 2.0)); // a 54 cm "spine" lying along the table
	const FBox AlongX(FVector(-27.0, -2.0, -2.0), FVector(27.0, 2.0, 2.0));
	const FBox Round(FVector(-3.0), FVector(3.0));
	TestEqual(TEXT("part along Y is turned 90"), TrayAlignYawDeg(AlongY, FQuat::Identity, FVector::OneVector), 90.0, 1e-6);
	TestEqual(TEXT("part already across stays"), TrayAlignYawDeg(AlongX, FQuat::Identity, FVector::OneVector), 0.0, 1e-6);
	TestEqual(TEXT("round part stays"), TrayAlignYawDeg(Round, FQuat::Identity, FVector::OneVector), 0.0, 1e-6);

	const FQuat Turned(FVector::UpVector, UE_HALF_PI);
	TestTrue(TEXT("turned footprint is narrow in Y"), FootprintXY(AlongY, Turned, FVector::OneVector).Y < 5.0);

	TestEqual(TEXT("long part: small wobble only"), ScatterYawLimitDeg(FVector2D(54.0, 4.0), 40.0), 8.0, 1e-6);
	TestEqual(TEXT("small part: full scatter yaw"), ScatterYawLimitDeg(FVector2D(10.0, 6.0), 40.0), 40.0, 1e-6);

	TestEqual(TEXT("narrow part keeps its offset"), ClampScatterY(10.0, 4.0), 10.0, 1e-6);
	TestEqual(TEXT("wide part is pulled in to stay on the tray"), ClampScatterY(10.0, 30.0), 5.0, 1e-6);
	TestEqual(TEXT("wider than the tray: centred"), ClampScatterY(-8.0, 50.0), 0.0, 1e-6);
	return true;
}

#endif
