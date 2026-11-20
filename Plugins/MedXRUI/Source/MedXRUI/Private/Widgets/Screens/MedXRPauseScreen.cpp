#include "Widgets/Screens/MedXRPauseScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRText.h"
#include "Widgets/Screens/MedXRScreenParts.h"
#include "Widgets/Screens/MedXRSettingsScreen.h"

#define LOCTEXT_NAMESPACE "MedXRPauseScreen"

using namespace MedXRScreenParts;

UMedXRPauseScreen::UMedXRPauseScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ViewModelClass = UMedXRPauseViewModel::StaticClass();
	SettingsScreenClass = UMedXRPauseSettingsScreen::StaticClass();
}

void UMedXRPauseScreen::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens::Space;

	UCommonBorder* Panel = MakeBorder(Tree, TEXT("Panel"), UMedXRBorderStyle_Panel::StaticClass(), FMargin(Space6));
	Tree.RootWidget = MakeFixedWidth(Tree, TEXT("Width"), WidthPx, Panel);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// Same header rhythm as the StepCard: caption line, then the title.
	ContextText = MakeMutedText(Tree, TEXT("Context"), EMedXRTypeStyle::Caption);
	AddRow(*Column, ContextText, 0.f);

	TitleText = MakeText(Tree, TEXT("Title"), EMedXRTypeStyle::Heading, LOCTEXT("Paused", "Paused"));
	AddRow(*Column, TitleText, Space2);

	ResumeButton = MakeButton(Tree, TEXT("Resume"), EMedXRButtonVariant::Primary, LOCTEXT("Resume", "Resume"), EMedXRIcon::Play);
	AddRow(*Column, ResumeButton, Space6);

	RestartButton = MakeButton(Tree, TEXT("Restart"), EMedXRButtonVariant::Secondary, LOCTEXT("Restart", "Restart"), EMedXRIcon::Restart);
	AddRow(*Column, RestartButton, Space4);

	SettingsButton = MakeButton(Tree, TEXT("Settings"), EMedXRButtonVariant::Secondary, LOCTEXT("Settings", "Settings"), EMedXRIcon::Gear);
	AddRow(*Column, SettingsButton, Space4);

	GuidesButton = MakeButton(Tree, TEXT("Guides"), EMedXRButtonVariant::Secondary, LOCTEXT("HideGuides", "Hide guides"), EMedXRIcon::Info);
	AddRow(*Column, GuidesButton, Space4);

	HubButton = MakeButton(Tree, TEXT("ReturnToHub"), EMedXRButtonVariant::Secondary, LOCTEXT("ReturnToHub", "Return to hub"), EMedXRIcon::Home);
	AddRow(*Column, HubButton, Space4);

	ResumeButton->OnClicked().AddUObject(this, &UMedXRPauseScreen::HandleResume);
	RestartButton->OnClicked().AddUObject(this, &UMedXRPauseScreen::HandleRestart);
	SettingsButton->OnClicked().AddUObject(this, &UMedXRPauseScreen::HandleSettings);
	GuidesButton->OnClicked().AddUObject(this, &UMedXRPauseScreen::HandleToggleGuides);
	HubButton->OnClicked().AddUObject(this, &UMedXRPauseScreen::HandleReturnToHub);
}

void UMedXRPauseScreen::NativeRefresh()
{
	const UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>();
	const bool bInHub = VM && VM->GetbInHub();
	const bool bGuidesOn = !VM || VM->GetbGuidesOn();
	const FText Context = VM ? VM->GetContext() : FText::GetEmpty();

	if (ContextText)
	{
		ContextText->SetText(Context);
		ContextText->SetVisibility(Context.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (GuidesButton)
	{
		GuidesButton->SetLabel(bGuidesOn ? LOCTEXT("HideGuides", "Hide guides") : LOCTEXT("ShowGuides", "Show guides"));
	}
	// In the hub there is nothing to restart and nowhere to return to.
	const ESlateVisibility ModuleOnly = bInHub ? ESlateVisibility::Collapsed : ESlateVisibility::Visible;
	if (RestartButton)
	{
		RestartButton->SetVisibility(ModuleOnly);
	}
	if (HubButton)
	{
		HubButton->SetVisibility(ModuleOnly);
	}
	// Settings needs a host to push onto (as the hub's gear).
	if (SettingsButton)
	{
		SettingsButton->SetVisibility(GetHost() && SettingsScreenClass ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	// Commands need a viewmodel to go anywhere.
	for (UMedXRButton* Button : { ResumeButton.Get(), RestartButton.Get(), SettingsButton.Get(), GuidesButton.Get(), HubButton.Get() })
	{
		if (Button)
		{
			Button->SetIsInteractionEnabled(VM != nullptr);
		}
	}
}

UWidget* UMedXRPauseScreen::NativeGetDesiredFocusTarget() const
{
	return ResumeButton;
}

void UMedXRPauseScreen::HandleResume()
{
	if (UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>())
	{
		VM->Resume();
	}
}

void UMedXRPauseScreen::HandleRestart()
{
	if (UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>())
	{
		VM->Restart();
	}
}

void UMedXRPauseScreen::HandleSettings()
{
	UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>();
	if (VM && SettingsScreenClass && GetHost())
	{
		PushOnHost(SettingsScreenClass, VM->OpenSettings());
	}
}

void UMedXRPauseScreen::HandleToggleGuides()
{
	if (UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>())
	{
		VM->ToggleGuides();
	}
}

void UMedXRPauseScreen::HandleReturnToHub()
{
	if (UMedXRPauseViewModel* VM = GetViewModelAs<UMedXRPauseViewModel>())
	{
		VM->ReturnToHub();
	}
}

#undef LOCTEXT_NAMESPACE
