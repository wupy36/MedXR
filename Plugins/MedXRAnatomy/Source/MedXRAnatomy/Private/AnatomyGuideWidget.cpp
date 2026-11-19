#include "AnatomyGuideWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/Components/MedXRSnapStatus.h"
#include "Widgets/Components/MedXRStepCard.h"
#include "Widgets/Screens/MedXRScreenParts.h"

void UAnatomyGuideWidget::BuildDefaultTree(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Tree.RootWidget = Column;

	StepCard = Tree.ConstructWidget<UMedXRStepCard>(UMedXRStepCard::StaticClass(), TEXT("StepCard"));
	MedXRScreenParts::AddRow(*Column, StepCard, 0.f);

	SnapStatus = Tree.ConstructWidget<UMedXRSnapStatus>(UMedXRSnapStatus::StaticClass(), TEXT("SnapStatus"));
	MedXRScreenParts::AddRow(*Column, SnapStatus, MedXRTokens::Space::Space4, HAlign_Left);
}

void UAnatomyGuideWidget::NativeRefresh()
{
	const UMedXRGuideViewModel* Guide = GetViewModelAs<UMedXRGuideViewModel>();
	UMedXRStepViewModel* StepVM = Guide ? Guide->GetStep() : nullptr;
	UMedXRSnapViewModel* SnapVM = Guide ? Guide->GetSnap() : nullptr;

	SetVisibility(Guide && Guide->GetbVisible() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	// The components bind to their own viewmodels; only hand them over when the guide's change.
	if (StepCard && StepCard->GetViewModel() != StepVM)
	{
		StepCard->SetViewModel(StepVM);
	}
	if (SnapStatus && SnapStatus->GetViewModel() != SnapVM)
	{
		SnapStatus->SetViewModel(SnapVM);
	}
}
