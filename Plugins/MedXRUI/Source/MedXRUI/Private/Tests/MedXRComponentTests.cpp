#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/BorderSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Misc/AutomationTest.h"
#include "Training/MedXRModuleDef.h"
#include "UObject/Package.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/Components/MedXRAlarmBanner.h"
#include "Widgets/Components/MedXRModuleCard.h"
#include "Widgets/Components/MedXRSegmentedControl.h"
#include "Widgets/Components/MedXRSnapStatus.h"
#include "Widgets/Components/MedXRStepCard.h"
#include "Widgets/Components/MedXRVitalReadout.h"
#include "Widgets/Components/MedXRWaveform.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/Screens/MedXRPauseScreen.h"
#include "Widgets/Screens/MedXRScreenHost.h"
#include "Widgets/Screens/MedXRSettingsScreen.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#if WITH_DEV_AUTOMATION_TESTS

/*
 * Component widgets are created the way the UMG designer creates them: owned by a transient widget tree, with no
 * world, player or Slate widget. Initialize() builds the C++ default tree and SetViewModel()/Refresh() run
 * NativeRefresh, so visibility, labels and enabled state can be checked on the UWidgets directly.
 */
namespace MedXRComponentTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	template <typename T>
	T* MakeWidget()
	{
		UWidgetTree* Owner = NewObject<UWidgetTree>(GetTransientPackage(), NAME_None, RF_Transient);
		return CreateWidget<T>(Owner, T::StaticClass());
	}

	template <typename T>
	T* MakeVM()
	{
		return NewObject<T>(GetTransientPackage(), NAME_None, RF_Transient);
	}

	template <typename T>
	T* Find(UUserWidget* Widget, const TCHAR* Name)
	{
		return Widget && Widget->WidgetTree ? Cast<T>(Widget->WidgetTree->FindWidget(FName(Name))) : nullptr;
	}

	bool IsShown(const UWidget* W)
	{
		return W && W->GetVisibility() != ESlateVisibility::Collapsed && W->GetVisibility() != ESlateVisibility::Hidden;
	}

	/** Null viewmodel collapses; a viewmodel shows it again. */
	template <typename TWidget, typename TVM>
	void CheckCollapsesWithoutViewModel(FAutomationTestBase& Test, const TCHAR* What, TFunction<void(TVM*)> Prepare = nullptr)
	{
		TWidget* W = MakeWidget<TWidget>();
		if (!Test.TestNotNull(FString::Printf(TEXT("%s created"), What), W))
		{
			return;
		}
		W->SetViewModel(nullptr);
		Test.TestEqual(FString::Printf(TEXT("%s collapsed with null viewmodel"), What), W->GetVisibility(), ESlateVisibility::Collapsed);

		TVM* VM = MakeVM<TVM>();
		if (Prepare)
		{
			Prepare(VM);
		}
		W->SetViewModel(VM);
		Test.TestTrue(FString::Printf(TEXT("%s shown with a viewmodel"), What), IsShown(W));

		W->SetViewModel(nullptr);
		Test.TestEqual(FString::Printf(TEXT("%s collapsed again after clearing"), What), W->GetVisibility(), ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRComponentNullViewModelTest, "MedXR.UI.Components.CollapseWithoutViewModel", MedXRComponentTests::Flags)
bool FMedXRComponentNullViewModelTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	CheckCollapsesWithoutViewModel<UMedXRStepCard, UMedXRStepViewModel>(*this, TEXT("StepCard"));
	CheckCollapsesWithoutViewModel<UMedXRVitalReadout, UMedXRVitalViewModel>(*this, TEXT("VitalReadout"));
	CheckCollapsesWithoutViewModel<UMedXRModuleCard, UMedXRModuleCardViewModel>(*this, TEXT("ModuleCard"));
	CheckCollapsesWithoutViewModel<UMedXRAlarmBanner, UMedXRAlarmViewModel>(*this, TEXT("AlarmBanner"),
		[](UMedXRAlarmViewModel* VM) { VM->SetPriority(EMedXRAlarmPriority::Medium); });
	CheckCollapsesWithoutViewModel<UMedXRSnapStatus, UMedXRSnapViewModel>(*this, TEXT("SnapStatus"),
		[](UMedXRSnapViewModel* VM) { VM->SetbVisible(true); });
	return true;
}

// AlarmBanner and SnapStatus also hide on their own "nothing to show" states.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRComponentHiddenStatesTest, "MedXR.UI.Components.HiddenStates", MedXRComponentTests::Flags)
bool FMedXRComponentHiddenStatesTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;

	UMedXRAlarmBanner* Banner = MakeWidget<UMedXRAlarmBanner>();
	UMedXRAlarmViewModel* Alarm = MakeVM<UMedXRAlarmViewModel>();
	Banner->SetViewModel(Alarm);
	TestEqual(TEXT("banner collapsed at priority None"), Banner->GetVisibility(), ESlateVisibility::Collapsed);
	Alarm->SetPriority(EMedXRAlarmPriority::High);
	TestTrue(TEXT("banner shown at priority High (field change refreshes)"), IsShown(Banner));
	Alarm->SetPriority(EMedXRAlarmPriority::None);
	TestEqual(TEXT("banner collapsed when the alarm clears"), Banner->GetVisibility(), ESlateVisibility::Collapsed);

	UMedXRSnapStatus* Snap = MakeWidget<UMedXRSnapStatus>();
	UMedXRSnapViewModel* SnapVM = MakeVM<UMedXRSnapViewModel>();
	Snap->SetViewModel(SnapVM);
	TestEqual(TEXT("snap collapsed while bVisible is false"), Snap->GetVisibility(), ESlateVisibility::Collapsed);
	SnapVM->SetbVisible(true);
	TestTrue(TEXT("snap shown when bVisible"), IsShown(Snap));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRStepCardButtonsTest, "MedXR.UI.Components.StepCardButtons", MedXRComponentTests::Flags)
bool FMedXRStepCardButtonsTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	UMedXRStepCard* Card = MakeWidget<UMedXRStepCard>();
	UMedXRStepViewModel* VM = MakeVM<UMedXRStepViewModel>();
	VM->SetTitle(FText::FromString(TEXT("Power on")));
	Card->SetViewModel(VM);

	UMedXRButton* Primary = Find<UMedXRButton>(Card, TEXT("Primary"));
	UMedXRButton* Secondary = Find<UMedXRButton>(Card, TEXT("Secondary"));
	UWidget* Actions = Find<UWidget>(Card, TEXT("Actions"));
	if (!TestNotNull(TEXT("primary button"), Primary) || !TestNotNull(TEXT("secondary button"), Secondary) || !TestNotNull(TEXT("actions row"), Actions))
	{
		return true;
	}

	TestFalse(TEXT("primary hidden with empty label"), IsShown(Primary));
	TestFalse(TEXT("secondary hidden with empty label"), IsShown(Secondary));
	TestFalse(TEXT("actions row hidden with no buttons"), IsShown(Actions));

	VM->SetPrimaryLabel(FText::FromString(TEXT("Next")));
	TestTrue(TEXT("primary shown once labelled"), IsShown(Primary));
	TestTrue(TEXT("actions row shown"), IsShown(Actions));
	TestFalse(TEXT("secondary still hidden"), IsShown(Secondary));
	TestEqual(TEXT("primary label"), Primary->GetLabel().ToString(), FString(TEXT("Next")));
	TestTrue(TEXT("primary enabled by default"), Primary->GetIsEnabled());

	VM->SetbPrimaryEnabled(false);
	TestFalse(TEXT("primary follows bPrimaryEnabled = false"), Primary->GetIsEnabled());
	VM->SetbPrimaryEnabled(true);
	TestTrue(TEXT("primary follows bPrimaryEnabled = true"), Primary->GetIsEnabled());

	VM->SetSecondaryLabel(FText::FromString(TEXT("Hint")));
	TestTrue(TEXT("secondary shown once labelled"), IsShown(Secondary));

	VM->SetPrimaryLabel(FText::GetEmpty());
	TestFalse(TEXT("primary hidden again when the label clears"), IsShown(Primary));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRAlarmSilenceTest, "MedXR.UI.Components.AlarmSilence", MedXRComponentTests::Flags)
bool FMedXRAlarmSilenceTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	UMedXRAlarmBanner* Banner = MakeWidget<UMedXRAlarmBanner>();
	UMedXRAlarmViewModel* VM = MakeVM<UMedXRAlarmViewModel>();
	VM->SetPriority(EMedXRAlarmPriority::High);
	VM->SetTitle(FText::FromString(TEXT("Circuit disconnected")));
	Banner->SetViewModel(VM);

	UMedXRButton* Silence = Find<UMedXRButton>(Banner, TEXT("Silence"));
	if (!TestNotNull(TEXT("silence button"), Silence))
	{
		return true;
	}
	TestFalse(TEXT("silence hidden when the alarm cannot be silenced"), IsShown(Silence));

	VM->SetbCanSilence(true);
	TestTrue(TEXT("silence shown when allowed"), IsShown(Silence));
	TestEqual(TEXT("label reads Silence"), Silence->GetLabel().ToString(), FString(TEXT("Silence")));
	TestTrue(TEXT("silence enabled"), Silence->GetIsEnabled());

	int32 Requests = 0;
	VM->OnSilence.AddLambda([&Requests]() { ++Requests; });
	VM->Silence();
	TestEqual(TEXT("Silence() command broadcasts"), Requests, 1);

	VM->SetbSilenced(true);
	TestEqual(TEXT("label reads Silenced"), Silence->GetLabel().ToString(), FString(TEXT("Silenced")));
	TestFalse(TEXT("silenced button disabled"), Silence->GetIsEnabled());

	VM->SetbSilenced(false);
	TestEqual(TEXT("label back to Silence"), Silence->GetLabel().ToString(), FString(TEXT("Silence")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRSegmentedSelectionTest, "MedXR.UI.Components.SegmentedSelection", MedXRComponentTests::Flags)
bool FMedXRSegmentedSelectionTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	UMedXRSegmentedControl* Seg = MakeWidget<UMedXRSegmentedControl>();
	if (!TestNotNull(TEXT("segmented control"), Seg))
	{
		return true;
	}
	Seg->SetOptions(UMedXRSegmentedControl::TrainingModeOptions());
	TestEqual(TEXT("three training modes"), Seg->GetOptions().Num(), 3);
	TestEqual(TEXT("Learn hint"), Seg->GetOptions()[0].Hint.ToString(), FString(TEXT("Guided, hints on")));

	TArray<int32> Fired;
	Seg->OnSelectionChangedNative.AddLambda([&Fired](int32 Index) { Fired.Add(Index); });

	Seg->SetSelectedIndex(2);
	TestEqual(TEXT("programmatic select applies"), Seg->GetSelectedIndex(), 2);
	TestEqual(TEXT("programmatic select does not broadcast"), Fired.Num(), 0);

	Seg->SelectOptionFromUser(1);
	TestEqual(TEXT("user pick applies"), Seg->GetSelectedIndex(), 1);
	if (TestEqual(TEXT("user pick broadcasts once"), Fired.Num(), 1))
	{
		TestEqual(TEXT("broadcast index"), Fired[0], 1);
	}

	Seg->SelectOptionFromUser(1);
	TestEqual(TEXT("picking the selected option again does not broadcast"), Fired.Num(), 1);

	Seg->SetSelectedIndex(0, true);
	TestEqual(TEXT("SetSelectedIndex with bBroadcast fires"), Fired.Num(), 2);

	Seg->SetSelectedIndex(7, true);
	TestEqual(TEXT("out-of-range index ignored"), Seg->GetSelectedIndex(), 0);
	TestEqual(TEXT("out-of-range index does not broadcast"), Fired.Num(), 2);

	// Exactly one option button is selected, and it is the selected index.
	int32 SelectedButtons = 0;
	int32 SelectedButtonIndex = INDEX_NONE;
	int32 ButtonIndex = 0;
	Seg->WidgetTree->ForEachWidget([&](UWidget* W)
	{
		if (const UMedXRButton* B = Cast<UMedXRButton>(W))
		{
			if (B->GetSelected())
			{
				++SelectedButtons;
				SelectedButtonIndex = ButtonIndex;
			}
			++ButtonIndex;
		}
	});
	TestEqual(TEXT("three option buttons"), ButtonIndex, 3);
	TestEqual(TEXT("one selected button"), SelectedButtons, 1);
	TestEqual(TEXT("selected button matches index"), SelectedButtonIndex, 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Waveform has no viewmodel requirement: without a source it draws the design system's demo breath.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRWaveformDemoTest, "MedXR.UI.Components.WaveformDemoData", MedXRComponentTests::Flags)
bool FMedXRWaveformDemoTest::RunTest(const FString&)
{
	FMedXRWaveformData Pressure;
	UMedXRWaveform::MakeDemoData(EMedXRWaveChannel::Pressure, Pressure);
	TestEqual(TEXT("241 pressure points"), Pressure.Points.Num(), 241);
	TestEqual(TEXT("pressure baseline at PEEP level 0.2"), Pressure.Baseline, 0.2f);
	TestEqual(TEXT("pressure range starts at 0"), Pressure.MinValue, 0.f);

	FMedXRWaveformData Flow;
	UMedXRWaveform::MakeDemoData(EMedXRWaveChannel::Flow, Flow);
	TestEqual(TEXT("flow is bipolar"), Flow.MinValue, -1.f);
	TestEqual(TEXT("flow baseline at zero"), Flow.Baseline, 0.f);
	float MinY = TNumericLimits<float>::Max();
	for (const FVector2f& P : Flow.Points)
	{
		MinY = FMath::Min(MinY, P.Y);
	}
	TestTrue(TEXT("flow goes negative on exhale"), MinY < 0.f);

	UMedXRWaveform* Wave = MedXRComponentTests::MakeWidget<UMedXRWaveform>();
	if (TestNotNull(TEXT("waveform"), Wave))
	{
		TestNull(TEXT("no source without viewmodel"), Wave->ResolveSource());
		Wave->SetSource(MedXRComponentTests::MakeVM<UMedXRStepViewModel>());
		TestNull(TEXT("an object that does not implement the interface is rejected"), Wave->ResolveSource());
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// A world panel sets the host's viewmodel before the host is constructed. The root screen must not be added to the
// activatable stack until the stack has its Slate widget (CommonUI never activates a screen added earlier: blank).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHostRootAfterConstructTest, "MedXR.UI.Screens.HostPushesRootAfterConstruct", MedXRComponentTests::Flags)
bool FMedXRHostRootAfterConstructTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	UMedXRPauseHost* Host = MakeWidget<UMedXRPauseHost>();
	if (!TestNotNull(TEXT("pause host"), Host))
	{
		return true;
	}
	UMedXRPauseViewModel* VM = MakeVM<UMedXRPauseViewModel>();
	Host->SetViewModel(VM);
	TestEqual(TEXT("no screen before construction"), Host->GetNumScreens(), 0);

	// Keep the Slate widget alive for the whole test: the stack only counts as live while it has one.
	const TSharedRef<SWidget> Slate = Host->TakeWidget(); // builds Slate and runs NativeConstruct
	if (TestEqual(TEXT("root pushed on construction"), Host->GetNumScreens(), 1))
	{
		UMedXRScreen* Root = Host->GetRootScreen();
		TestTrue(TEXT("root is the pause screen"), Root && Root->IsA<UMedXRPauseScreen>());
		TestTrue(TEXT("root got the host viewmodel"), Root && Root->GetViewModel() == VM);
	}

	UMedXRPauseViewModel* Second = MakeVM<UMedXRPauseViewModel>();
	Host->SetViewModel(Second);
	TestEqual(TEXT("re-binding does not push again"), Host->GetNumScreens(), 1);
	UMedXRScreen* Root = Host->GetRootScreen();
	TestTrue(TEXT("new viewmodel forwarded to root"), Root && Root->GetViewModel() == Second);

	// Pause > Settings: pushed over the root, Done (PopScreen) returns to it.
	UMedXRScreen* Settings = Host->PushScreen(UMedXRPauseSettingsScreen::StaticClass(), Second->OpenSettings());
	TestTrue(TEXT("settings pushed on the pause host"), Settings && Settings->IsA<UMedXRPauseSettingsScreen>());
	TestEqual(TEXT("two screens"), Host->GetNumScreens(), 2);
	TestTrue(TEXT("settings got the pause's settings viewmodel"), Settings && Settings->GetViewModel() == Second->GetSettingsViewModel());
	TestTrue(TEXT("pop returns to pause"), Host->PopScreen());
	// The stack releases a removed screen after its transition (a later frame); it is deactivated at once.
	TestFalse(TEXT("popped settings is deactivated"), Settings && Settings->IsActivated());

	// A push requested before construction waits and lands above the root.
	UMedXRPauseHost* Early = MakeWidget<UMedXRPauseHost>();
	Early->SetViewModel(MakeVM<UMedXRPauseViewModel>());
	TestNull(TEXT("early push is deferred"), Early->PushScreen(UMedXRPauseSettingsScreen::StaticClass(), nullptr));
	TestEqual(TEXT("nothing on the stack before construction"), Early->GetNumScreens(), 0);
	const TSharedRef<SWidget> EarlySlate = Early->TakeWidget();
	if (TestEqual(TEXT("root and the deferred screen after construction"), Early->GetNumScreens(), 2))
	{
		TestTrue(TEXT("root first"), Early->GetRootScreen() && Early->GetRootScreen()->IsA<UMedXRPauseScreen>());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRHubHostHoldsHeightTest, "MedXR.UI.Screens.HubHostHoldsHeight", MedXRComponentTests::Flags)
bool FMedXRHubHostHoldsHeightTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	UMedXRHubHost* Host = MakeWidget<UMedXRHubHost>();
	if (!TestNotNull(TEXT("hub host"), Host))
	{
		return true;
	}
	// A hub with three cards and no world context (InitializeViewModel would query the Asset Manager).
	UMedXRHubViewModel* Hub = MakeVM<UMedXRHubViewModel>();
	TArray<UMedXRModuleDef*> Modules;
	for (int32 K = 0; K < 3; ++K)
	{
		UMedXRModuleDef* Def = NewObject<UMedXRModuleDef>(GetTransientPackage(), NAME_None, RF_Transient);
		Def->DisplayName = FText::FromString(FString::Printf(TEXT("Module %d"), K));
		Def->SortOrder = K;
		Def->StepCount = 5;
		Modules.Add(Def);
	}
	Hub->SetModules(Modules);
	Host->SetViewModel(Hub);

	const TSharedRef<SWidget> Slate = Host->TakeWidget();
	Slate->SlatePrepass(1.f);
	const float HubHeight = Slate->GetDesiredSize().Y;
	TestTrue(TEXT("hub host has a height"), HubHeight > 100.f);

	// Settings (shorter than the hub) pushed on top: the host must not shrink, or the world panel re-centres.
	UMedXRScreen* Settings = Host->PushScreen(UMedXRSettingsScreen::StaticClass(), MakeVM<UMedXRSettingsViewModel>());
	TestTrue(TEXT("settings pushed on the hub host"), Settings && Settings->IsA<UMedXRSettingsScreen>());
	Slate->SlatePrepass(1.f);
	const float WithSettings = Slate->GetDesiredSize().Y;
	TestTrue(FString::Printf(TEXT("host holds the hub height with settings open (%.0f -> %.0f)"), HubHeight, WithSettings),
		WithSettings >= HubHeight - 0.5f);
	TestTrue(FString::Printf(TEXT("held height covers the hub (%.0f, hub %.0f)"), Host->GetHeldHeight(), HubHeight),
		Host->GetHeldHeight() >= HubHeight - 0.5f);

	TestTrue(TEXT("Done returns to the hub"), Host->PopScreen());
	Slate->SlatePrepass(1.f);
	TestTrue(TEXT("host keeps its height after Done"), Slate->GetDesiredSize().Y >= WithSettings - 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedXRSegmentFillAfterConstructTest, "MedXR.UI.Segment.FillAfterConstruct", MedXRComponentTests::Flags)
bool FMedXRSegmentFillAfterConstructTest::RunTest(const FString&)
{
	using namespace MedXRComponentTests;
	// The settings screen switches fill on after the control's tree exists (ConstructWidget runs Initialize).
	UMedXRSegmentedControl* Control = MakeWidget<UMedXRSegmentedControl>();
	if (!TestNotNull(TEXT("segmented control"), Control))
	{
		return true;
	}
	TArray<FMedXRSegmentOption> Options;
	Options.AddDefaulted(2);
	Options[0].Label = FText::FromString(TEXT("Standing"));
	Options[1].Label = FText::FromString(TEXT("Seated"));
	Control->SetFillWidth(true);
	Control->SetOptions(Options);

	UCommonBorder* Track = Find<UCommonBorder>(Control, TEXT("Track"));
	const UBorderSlot* TrackSlot = Track ? Cast<UBorderSlot>(Track->GetContentSlot()) : nullptr;
	TestTrue(TEXT("track content slot fills"), TrackSlot && TrackSlot->GetHorizontalAlignment() == HAlign_Fill);
	UHorizontalBox* Row = Find<UHorizontalBox>(Control, TEXT("Options"));
	if (TestTrue(TEXT("two options"), Row && Row->GetChildrenCount() == 2))
	{
		for (int32 K = 0; K < 2; ++K)
		{
			const UHorizontalBoxSlot* S = Cast<UHorizontalBoxSlot>(Row->GetChildAt(K)->Slot);
			TestTrue(FString::Printf(TEXT("option %d shares the row"), K), S && S->GetSize().SizeRule == ESlateSizeRule::Fill);
		}
	}

	// Laid out 560 px wide, each option gets half (minus the 4 px track padding and the 4 px gap), not 168 px.
	const TSharedRef<SWidget> Slate = Control->TakeWidget();
	Slate->SlatePrepass(1.f);
	const FGeometry Root = FGeometry::MakeRoot(FVector2D(560.f, 96.f), FSlateLayoutTransform());
	FArrangedChildren Level1(EVisibility::Visible);
	Slate->ArrangeChildren(Root, Level1);
	UWidget* First = Row ? Row->GetChildAt(0) : nullptr;
	if (First && First->GetCachedWidget().IsValid())
	{
		// Walk down the arranged tree until the first option's Slate widget is found.
		TFunction<bool(const FArrangedWidget&, float&)> FindWidth = [&](const FArrangedWidget& Node, float& OutWidth) -> bool
		{
			if (Node.Widget == First->GetCachedWidget())
			{
				OutWidth = Node.Geometry.GetLocalSize().X;
				return true;
			}
			FArrangedChildren Kids(EVisibility::Visible);
			Node.Widget->ArrangeChildren(Node.Geometry, Kids);
			for (int32 I = 0; I < Kids.Num(); ++I)
			{
				if (FindWidth(Kids[I], OutWidth))
				{
					return true;
				}
			}
			return false;
		};
		float Width = 0.f;
		bool bFound = false;
		for (int32 I = 0; I < Level1.Num() && !bFound; ++I)
		{
			bFound = FindWidth(Level1[I], Width);
		}
		if (TestTrue(TEXT("first option arranged"), bFound))
		{
			TestTrue(FString::Printf(TEXT("first option fills half the track (%.0f px)"), Width), Width > 260.f);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
