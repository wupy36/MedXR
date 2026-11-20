#include "Widgets/Screens/MedXRSettingsScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/Components/MedXRSegmentedControl.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRText.h"
#include "Widgets/Screens/MedXRScreenParts.h"

#define LOCTEXT_NAMESPACE "MedXRSettingsScreen"

using namespace MedXRScreenParts;

UMedXRSettingsScreen::UMedXRSettingsScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ViewModelClass = UMedXRSettingsViewModel::StaticClass();
	// Not a back handler: the project has no CommonUI default back action, so CommonUI logged
	// "Cannot create action binding ... no action provided". Done closes the screen; Escape opens pause.
}

void UMedXRSettingsScreen::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens::Space;

	UCommonBorder* Panel = MakeBorder(Tree, TEXT("Panel"), UMedXRBorderStyle_PanelPlain::StaticClass(), FMargin(Space8));
	Tree.RootWidget = MakeFixedWidth(Tree, TEXT("Width"), WidthPx, Panel);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// Header, in the hub's type: Display title and a muted subtitle 8 px under it.
	AddRow(*Column, MakeText(Tree, TEXT("Title"), EMedXRTypeStyle::Display, LOCTEXT("Title", "Comfort")), 0.f);
	AddRow(*Column, MakeMutedText(Tree, TEXT("Subtitle"), EMedXRTypeStyle::Body,
		LOCTEXT("Subtitle", "Set up the headset the way that suits you.")), Space2);

	SeatedControl = AddSettingRow(Tree, *Column, TEXT("Seated"), LOCTEXT("Position", "Play position"),
		LOCTEXT("PositionHint", "Seated raises the view to standing height."),
		{ LOCTEXT("Standing", "Standing"), LOCTEXT("Seated", "Seated") }, true);
	TurnControl = AddSettingRow(Tree, *Column, TEXT("Turn"), LOCTEXT("Turning", "Turning"),
		LOCTEXT("TurningHint", "Snap turns in steps; smooth turns continuously."),
		{ LOCTEXT("Snap", "Snap"), LOCTEXT("Smooth", "Smooth") }, false);
	HandControl = AddSettingRow(Tree, *Column, TEXT("Hand"), LOCTEXT("Hand", "Main hand"),
		LOCTEXT("HandHint", "The wrist menu goes on the other wrist."),
		{ LOCTEXT("Right", "Right"), LOCTEXT("Left", "Left") }, false);
	HapticsControl = AddSettingRow(Tree, *Column, TEXT("Haptics"), LOCTEXT("Haptics", "Haptics"),
		LOCTEXT("HapticsHint", "Controller vibration on hover, press and snap."),
		{ LOCTEXT("Off", "Off"), LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High") }, false);

	SeatedControl->OnSelectionChanged.AddDynamic(this, &UMedXRSettingsScreen::HandleSeatedChanged);
	TurnControl->OnSelectionChanged.AddDynamic(this, &UMedXRSettingsScreen::HandleTurnChanged);
	HandControl->OnSelectionChanged.AddDynamic(this, &UMedXRSettingsScreen::HandleHandChanged);
	HapticsControl->OnSelectionChanged.AddDynamic(this, &UMedXRSettingsScreen::HandleHapticsChanged);

	// Actions, right-aligned like the StepCard's.
	DoneButton = MakeButton(Tree, TEXT("Done"), EMedXRButtonVariant::Primary, LOCTEXT("Done", "Done"), EMedXRIcon::Check);
	DoneButton->OnClicked().AddUObject(this, &UMedXRSettingsScreen::HandleDone);
	AddRow(*Column, DoneButton, Space8, HAlign_Right);
}

UMedXRSegmentedControl* UMedXRSettingsScreen::AddSettingRow(UWidgetTree& Tree, UVerticalBox& Column, FName Name,
	const FText& Label, const FText& Hint, TArray<FText> OptionLabels, bool bFirst)
{
	using namespace MedXRTokens::Space;

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *(Name.ToString() + TEXT("Row")));
	AddRow(Column, Row, bFirst ? Space8 : Space6);

	UVerticalBox* Words = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *(Name.ToString() + TEXT("Words")));
	AddColumn(*Row, Words, 0.f, VAlign_Center, /*bFill*/ true);
	AddRow(*Words, MakeText(Tree, *(Name.ToString() + TEXT("Label")), EMedXRTypeStyle::Heading, Label), 0.f);
	AddRow(*Words, MakeMutedText(Tree, *(Name.ToString() + TEXT("Hint")), EMedXRTypeStyle::Caption, Hint), 4.f);

	TArray<FMedXRSegmentOption> Options;
	for (FText& OptionLabel : OptionLabels)
	{
		FMedXRSegmentOption& Option = Options.AddDefaulted_GetRef();
		Option.Label = MoveTemp(OptionLabel);
	}
	UMedXRSegmentedControl* Control = Tree.ConstructWidget<UMedXRSegmentedControl>(UMedXRSegmentedControl::StaticClass(), Name);
	Control->SetOptions(Options);
	AddColumn(*Row, Control, Space6, VAlign_Center);
	return Control;
}

void UMedXRSettingsScreen::NativeRefresh()
{
	// With no viewmodel, show the defaults (FMedXRComfortSettings).
	const UMedXRSettingsViewModel* VM = GetViewModelAs<UMedXRSettingsViewModel>();
	const FMedXRComfortSettings Defaults;
	if (SeatedControl)
	{
		SeatedControl->SetSelectedIndex((VM ? VM->GetbSeated() : Defaults.bSeated) ? 1 : 0);
	}
	if (TurnControl)
	{
		TurnControl->SetSelectedIndex((VM ? VM->GetbSnapTurn() : Defaults.bSnapTurn) ? 0 : 1);
	}
	if (HandControl)
	{
		HandControl->SetSelectedIndex((VM ? VM->GetbLeftHanded() : Defaults.bLeftHanded) ? 1 : 0);
	}
	if (HapticsControl)
	{
		HapticsControl->SetSelectedIndex(static_cast<int32>(VM ? VM->GetHaptics() : Defaults.Haptics));
	}
}

UWidget* UMedXRSettingsScreen::NativeGetDesiredFocusTarget() const
{
	return DoneButton;
}

void UMedXRSettingsScreen::HandleSeatedChanged(int32 Index)
{
	if (UMedXRSettingsViewModel* VM = GetViewModelAs<UMedXRSettingsViewModel>())
	{
		VM->ChooseSeated(Index == 1);
	}
}

void UMedXRSettingsScreen::HandleTurnChanged(int32 Index)
{
	if (UMedXRSettingsViewModel* VM = GetViewModelAs<UMedXRSettingsViewModel>())
	{
		VM->ChooseSnapTurn(Index == 0);
	}
}

void UMedXRSettingsScreen::HandleHandChanged(int32 Index)
{
	if (UMedXRSettingsViewModel* VM = GetViewModelAs<UMedXRSettingsViewModel>())
	{
		VM->ChooseLeftHanded(Index == 1);
	}
}

void UMedXRSettingsScreen::HandleHapticsChanged(int32 Index)
{
	if (UMedXRSettingsViewModel* VM = GetViewModelAs<UMedXRSettingsViewModel>())
	{
		VM->ChooseHaptics(static_cast<EMedXRHapticStrength>(FMath::Clamp(Index, 0, static_cast<int32>(EMedXRHapticStrength::High))));
	}
}

void UMedXRSettingsScreen::HandleDone()
{
	PopSelf();
}

#undef LOCTEXT_NAMESPACE
