#include "Misc/AutomationTest.h"
#include "Training/MedXRModuleDef.h"
#include "UObject/Package.h"
#include "ViewModels/MedXRHubViewModels.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MedXRHubViewModelTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	UMedXRModuleDef* MakeModule(const TCHAR* Name, int32 SortOrder, bool bLocked = false, int32 StepCount = 5)
	{
		UMedXRModuleDef* Def = NewObject<UMedXRModuleDef>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UMedXRModuleDef::StaticClass(), Name), RF_Transient);
		Def->DisplayName = FText::FromString(Name);
		Def->SortOrder = SortOrder;
		Def->bLocked = bLocked;
		Def->StepCount = StepCount;
		return Def;
	}

	/**
	 * A hub with no world context: the training subsystem lookup returns null, so cards get default progress and
	 * Start/Restart have nobody to call. InitializeViewModel is deliberately not called (it would query the Asset Manager).
	 */
	UMedXRHubViewModel* MakeHub(const TArray<UMedXRModuleDef*>& Modules)
	{
		UMedXRHubViewModel* Hub = NewObject<UMedXRHubViewModel>(GetTransientPackage());
		Hub->SetModules(Modules);
		return Hub;
	}

	int32 CountSelected(const UMedXRHubViewModel* Hub)
	{
		int32 N = 0;
		for (const UMedXRModuleCardViewModel* Card : Hub->GetCards())
		{
			N += Card->GetbSelected() ? 1 : 0;
		}
		return N;
	}
}

// SetModules drops nulls and orders cards by SortOrder.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubSortTest, "MedXR.UI.Hub.SetModulesSortsBySortOrder", MedXRHubViewModelTests::Flags)
bool FMedXRHubSortTest::RunTest(const FString&)
{
	using namespace MedXRHubViewModelTests;
	UMedXRModuleDef* C = MakeModule(TEXT("C"), 30);
	UMedXRModuleDef* A = MakeModule(TEXT("A"), 10);
	UMedXRModuleDef* B = MakeModule(TEXT("B"), 20);
	UMedXRHubViewModel* Hub = MakeHub({ C, nullptr, A, B });

	const auto& Cards = Hub->GetCards();
	if (!TestEqual(TEXT("null dropped, three cards"), Cards.Num(), 3))
	{
		return true;
	}
	TestTrue(TEXT("first is SortOrder 10"), Cards[0]->GetModule() == A);
	TestTrue(TEXT("second is SortOrder 20"), Cards[1]->GetModule() == B);
	TestTrue(TEXT("third is SortOrder 30"), Cards[2]->GetModule() == C);
	TestEqual(TEXT("card title from module"), Cards[0]->GetTitle().ToString(), FString(TEXT("A")));
	TestEqual(TEXT("nothing selected initially"), CountSelected(Hub), 0);
	TestNull(TEXT("no selected card"), Hub->GetSelectedCard());

	// Re-setting replaces the cards rather than appending.
	Hub->SetModules({ B });
	TestEqual(TEXT("SetModules replaces"), Hub->GetCards().Num(), 1);
	return true;
}

// Selecting a card deselects the others; GetSelectedCard follows.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubSelectTest, "MedXR.UI.Hub.SelectingOneDeselectsOthers", MedXRHubViewModelTests::Flags)
bool FMedXRHubSelectTest::RunTest(const FString&)
{
	using namespace MedXRHubViewModelTests;
	UMedXRHubViewModel* Hub = MakeHub({ MakeModule(TEXT("A"), 0), MakeModule(TEXT("B"), 1), MakeModule(TEXT("C"), 2) });
	const auto& Cards = Hub->GetCards();

	Cards[0]->RequestSelect();
	TestTrue(TEXT("A selected"), Cards[0]->GetbSelected());
	TestEqual(TEXT("one selected"), CountSelected(Hub), 1);
	TestTrue(TEXT("selected card is A"), Hub->GetSelectedCard() == Cards[0]);

	Cards[2]->RequestSelect();
	TestFalse(TEXT("A deselected"), Cards[0]->GetbSelected());
	TestTrue(TEXT("C selected"), Cards[2]->GetbSelected());
	TestEqual(TEXT("still one selected"), CountSelected(Hub), 1);
	TestTrue(TEXT("selected card is C"), Hub->GetSelectedCard() == Cards[2]);

	Cards[2]->RequestSelect(); // re-selecting keeps it selected
	TestTrue(TEXT("C still selected"), Cards[2]->GetbSelected());
	TestEqual(TEXT("one selected after reselect"), CountSelected(Hub), 1);
	return true;
}

// A locked card can't be selected, and trying doesn't disturb the current selection.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubLockedTest, "MedXR.UI.Hub.LockedCardCannotBeSelected", MedXRHubViewModelTests::Flags)
bool FMedXRHubLockedTest::RunTest(const FString&)
{
	using namespace MedXRHubViewModelTests;
	UMedXRHubViewModel* Hub = MakeHub({ MakeModule(TEXT("Open"), 0), MakeModule(TEXT("Soon"), 1, /*bLocked*/ true) });
	const auto& Cards = Hub->GetCards();
	TestTrue(TEXT("locked flag copied to card"), Cards[1]->GetbLocked());

	Cards[1]->RequestSelect();
	TestFalse(TEXT("locked card not selected"), Cards[1]->GetbSelected());
	TestNull(TEXT("nothing selected"), Hub->GetSelectedCard());

	Cards[0]->RequestSelect();
	Cards[1]->RequestSelect();
	TestTrue(TEXT("open card stays selected"), Cards[0]->GetbSelected());
	TestFalse(TEXT("locked card still not selected"), Cards[1]->GetbSelected());

	Cards[1]->RequestStart(); // also ignored
	TestTrue(TEXT("start on locked card leaves selection alone"), Hub->GetSelectedCard() == Cards[0]);
	return true;
}

// Start/Restart on an unselected card is ignored; with no training subsystem (no world) nothing crashes either way.
// Note: without a subsystem, StartModule is unobservable here, so this checks the null path and that state is untouched.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubStartTest, "MedXR.UI.Hub.StartIgnoredUnlessSelected", MedXRHubViewModelTests::Flags)
bool FMedXRHubStartTest::RunTest(const FString&)
{
	using namespace MedXRHubViewModelTests;
	UMedXRHubViewModel* Hub = MakeHub({ MakeModule(TEXT("A"), 0), MakeModule(TEXT("B"), 1) });
	const auto& Cards = Hub->GetCards();

	Cards[1]->RequestStart();
	Cards[1]->RequestRestart();
	TestFalse(TEXT("start does not select"), Cards[1]->GetbSelected());
	TestNull(TEXT("still nothing selected"), Hub->GetSelectedCard());

	Cards[0]->RequestSelect();
	Cards[1]->RequestStart(); // not the selected card
	TestTrue(TEXT("selection unchanged by start on another card"), Hub->GetSelectedCard() == Cards[0]);

	Cards[0]->RequestStart();   // selected: reaches the (null) subsystem path
	Cards[0]->RequestRestart();
	TestTrue(TEXT("selected card survives start with no subsystem"), Cards[0]->GetbSelected());
	return true;
}

// Card progress: in progress shows Resume (HasProgress); completed fills the bar but shows Start.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubProgressTest, "MedXR.UI.Hub.CompletedVersusInProgress", MedXRHubViewModelTests::Flags)
bool FMedXRHubProgressTest::RunTest(const FString&)
{
	using namespace MedXRHubViewModelTests;
	UMedXRModuleDef* Def = MakeModule(TEXT("Vent"), 0, false, 6);
	UMedXRModuleCardViewModel* Card = NewObject<UMedXRModuleCardViewModel>(GetTransientPackage());

	Card->SetFromModule(Def, FMedXRModuleProgress());
	TestEqual(TEXT("fresh: 0 done"), Card->GetStepsDone(), 0);
	TestEqual(TEXT("step count from module"), Card->GetStepCount(), 6);
	TestFalse(TEXT("fresh: no progress"), Card->HasProgress());
	TestFalse(TEXT("fresh: not completed"), Card->GetbCompleted());

	FMedXRModuleProgress InProgress;
	InProgress.StepsDone = 2;
	Card->SetFromModule(Def, InProgress);
	TestEqual(TEXT("in progress: 2 done"), Card->GetStepsDone(), 2);
	TestTrue(TEXT("in progress: HasProgress"), Card->HasProgress());
	TestFalse(TEXT("in progress: not completed"), Card->GetbCompleted());

	FMedXRModuleProgress Done;
	Done.bCompleted = true;
	Done.StepsDone = 1; // a completed module restarted and abandoned early still reads Completed
	Card->SetFromModule(Def, Done);
	TestTrue(TEXT("completed flag"), Card->GetbCompleted());
	TestEqual(TEXT("completed: bar full"), Card->GetStepsDone(), 6);
	TestFalse(TEXT("completed: Start, not Resume"), Card->HasProgress());

	FMedXRModuleProgress Over;
	Over.StepsDone = 99;
	Card->SetFromModule(Def, Over);
	TestEqual(TEXT("steps clamped to count"), Card->GetStepsDone(), 6);
	TestFalse(TEXT("all steps done is not 'in progress'"), Card->HasProgress());

	// Via the hub with no subsystem, every card gets default (fresh) progress.
	UMedXRHubViewModel* Hub = MakeHub({ Def });
	TestFalse(TEXT("hub without subsystem: fresh progress"), Hub->GetCards()[0]->HasProgress());
	TestFalse(TEXT("hub without subsystem: not completed"), Hub->GetCards()[0]->GetbCompleted());
	return true;
}

// Pause > Settings: OpenSettings hands out a settings viewmodel on the persisted comfort settings (here, with no
// subsystem, the defaults), replaces the previous one, and is dropped when the pause viewmodel is deinitialised.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRPauseOpenSettingsTest, "MedXR.UI.Pause.OpenSettings", MedXRHubViewModelTests::Flags)
bool FMedXRPauseOpenSettingsTest::RunTest(const FString&)
{
	UMedXRPauseViewModel* Pause = NewObject<UMedXRPauseViewModel>(GetTransientPackage());
	int32 Opened = 0;
	Pause->OnSettingsOpened.AddLambda([&Opened]() { ++Opened; });
	TestNull(TEXT("no settings viewmodel before opening"), Pause->GetSettingsViewModel());

	UMedXRSettingsViewModel* First = Pause->OpenSettings();
	if (!TestNotNull(TEXT("OpenSettings returns a settings viewmodel"), First))
	{
		return true;
	}
	TestEqual(TEXT("OpenSettings broadcasts"), Opened, 1);
	TestTrue(TEXT("kept as the current settings viewmodel"), Pause->GetSettingsViewModel() == First);
	const FMedXRComfortSettings Defaults;
	TestEqual(TEXT("seated from comfort settings"), First->GetbSeated(), Defaults.bSeated);
	TestEqual(TEXT("snap turn from comfort settings"), First->GetbSnapTurn(), Defaults.bSnapTurn);
	TestEqual(TEXT("haptics from comfort settings"), First->GetHaptics(), Defaults.Haptics);

	UMedXRSettingsViewModel* Second = Pause->OpenSettings();
	TestTrue(TEXT("re-opening makes a fresh viewmodel"), Second && Second != First);
	TestTrue(TEXT("the fresh one is current"), Pause->GetSettingsViewModel() == Second);
	TestEqual(TEXT("broadcasts each time"), Opened, 2);

	Pause->DeinitializeViewModel();
	TestNull(TEXT("deinitialise drops the settings viewmodel"), Pause->GetSettingsViewModel());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
