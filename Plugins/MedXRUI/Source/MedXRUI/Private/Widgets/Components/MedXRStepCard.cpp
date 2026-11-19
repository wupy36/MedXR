#include "Widgets/Components/MedXRStepCard.h"

#include "CommonBorder.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRProgressBars.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

void UMedXRStepCard::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	USizeBox* Root = Make<USizeBox>(Tree, TEXT("Card"));
	Root->SetWidthOverride(520.f);
	Tree.RootWidget = Root;

	UCommonBorder* Panel = Make<UCommonBorder>(Tree, TEXT("Panel"));
	Panel->SetStyle(UMedXRBorderStyle_Panel::StaticClass());
	Panel->SetPadding(FMargin(Space::Space6));
	Root->AddChild(Panel);

	UVerticalBox* Column = Make<UVerticalBox>(Tree, TEXT("Column"));
	Panel->AddChild(Column);

	Progress = Make<UMedXRProgressBars>(Tree, TEXT("Progress"));
	AddV(Column, Progress);

	StepText = Text(Tree, TEXT("Step"), EMedXRTypeStyle::Caption);
	AddV(Column, StepText, Space::Space4);

	TitleText = Text(Tree, TEXT("Title"), EMedXRTypeStyle::Heading, true);
	AddV(Column, TitleText, Space::Space4);

	BodyText = Text(Tree, TEXT("Body"), EMedXRTypeStyle::Body, true);
	AddV(Column, BodyText, Space::Space4);

	Actions = Make<UHorizontalBox>(Tree, TEXT("Actions"));
	AddV(Column, Actions, Space::Space4 + Space::Space2, HAlign_Right);

	SecondaryButton = Make<UMedXRButton>(Tree, TEXT("Secondary"));
	SecondaryButton->SetVariant(EMedXRButtonVariant::Secondary);
	SecondaryButton->OnClicked().AddUObject(this, &UMedXRStepCard::HandleSecondary);
	AddH(Actions, SecondaryButton);

	PrimaryButton = Make<UMedXRButton>(Tree, TEXT("Primary"));
	PrimaryButton->SetVariant(EMedXRButtonVariant::Primary);
	PrimaryButton->OnClicked().AddUObject(this, &UMedXRStepCard::HandlePrimary);
	AddH(Actions, PrimaryButton, Space::Space4);
}

void UMedXRStepCard::NativeRefresh()
{
	const UMedXRStepViewModel* VM = GetViewModelAs<UMedXRStepViewModel>();
	if (!VM || !Progress)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	const int32 Total = FMath::Max(1, VM->GetTotal());
	const int32 Step = FMath::Clamp(VM->GetStep(), 1, Total);
	// Bars up to and including the current step are filled (bundle.js: i <= step).
	Progress->SetProgress(Step, Total);
	Show(Progress, VM->GetbShowProgress(), ESlateVisibility::HitTestInvisible);

	StepText->SetText(VM->GetModuleName().IsEmpty()
		? FText::Format(LOCTEXT("StepOf", "Step {0} of {1}"), Step, Total)
		: FText::Format(LOCTEXT("ModuleStepOf", "{0} · Step {1} of {2}"), VM->GetModuleName(), Step, Total));
	Show(StepText, VM->GetbShowProgress(), ESlateVisibility::HitTestInvisible);

	TitleText->SetText(VM->GetTitle());
	BodyText->SetText(VM->GetBody());
	Show(BodyText, !VM->GetBody().IsEmpty(), ESlateVisibility::HitTestInvisible);

	const bool bPrimary = !VM->GetPrimaryLabel().IsEmpty();
	const bool bSecondary = !VM->GetSecondaryLabel().IsEmpty();
	PrimaryButton->SetLabel(VM->GetPrimaryLabel());
	PrimaryButton->SetIsEnabled(VM->GetbPrimaryEnabled());
	SecondaryButton->SetLabel(VM->GetSecondaryLabel());
	Show(PrimaryButton, bPrimary, ESlateVisibility::Visible);
	Show(SecondaryButton, bSecondary, ESlateVisibility::Visible);
	Show(Actions, bPrimary || bSecondary);
}

void UMedXRStepCard::HandlePrimary()
{
	if (UMedXRStepViewModel* VM = GetViewModelAs<UMedXRStepViewModel>())
	{
		VM->Primary();
	}
}

void UMedXRStepCard::HandleSecondary()
{
	if (UMedXRStepViewModel* VM = GetViewModelAs<UMedXRStepViewModel>())
	{
		VM->Secondary();
	}
}

#undef LOCTEXT_NAMESPACE
