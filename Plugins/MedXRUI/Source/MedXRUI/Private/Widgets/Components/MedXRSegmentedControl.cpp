#include "Widgets/Components/MedXRSegmentedControl.h"

#include "CommonBorder.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRBorderStyles.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/MedXRButton.h"

using namespace MedXRBuild;

namespace
{
	constexpr float TrackPadding = 4.f;
	constexpr float OptionGap = 4.f;
}

TArray<FMedXRSegmentOption> UMedXRSegmentedControl::TrainingModeOptions()
{
	TArray<FMedXRSegmentOption> Out;
	for (EMedXRTrainingMode Mode : { EMedXRTrainingMode::Learn, EMedXRTrainingMode::Practice, EMedXRTrainingMode::Assess })
	{
		FMedXRSegmentOption& O = Out.AddDefaulted_GetRef();
		O.Label = UMedXRHubViewModel::ModeLabel(Mode);
		O.Hint = UMedXRHubViewModel::ModeHint(Mode);
	}
	return Out;
}

void UMedXRSegmentedControl::BuildDefaultTree(UWidgetTree& Tree)
{
	UCommonBorder* Border = Make<UCommonBorder>(Tree, TEXT("Track"));
	Border->SetStyle(UMedXRBorderStyle_Raised::StaticClass());
	Border->SetPadding(FMargin(TrackPadding));
	Border->SetHorizontalAlignment(bFillWidth ? HAlign_Fill : HAlign_Left);
	Tree.RootWidget = Border;
	TrackBorder = Border;

	Track = Make<UHorizontalBox>(Tree, TEXT("Options"));
	Border->AddChild(Track);
	RebuildOptions(); // designer-set Options
}

void UMedXRSegmentedControl::SetOptions(const TArray<FMedXRSegmentOption>& InOptions)
{
	Options = InOptions;
	SelectedIndex = Options.Num() > 0 ? FMath::Clamp(SelectedIndex, 0, Options.Num() - 1) : INDEX_NONE;
	RebuildOptions();
}

void UMedXRSegmentedControl::RebuildOptions()
{
	if (!Track || !WidgetTree)
	{
		return;
	}
	Track->ClearChildren();
	Buttons.Reset();
	for (int32 K = 0; K < Options.Num(); ++K)
	{
		UMedXRButton* B = WidgetTree->ConstructWidget<UMedXRButton>(UMedXRButton::StaticClass());
		B->SetVariant(EMedXRButtonVariant::Segment);
		B->SetIsToggleable(false);
		B->SetLabel(Options[K].Label);
		B->SetHint(Options[K].Hint);
		B->OnClicked().AddWeakLambda(this, [this, K]() { SelectOptionFromUser(K); });
		UHorizontalBoxSlot* S = AddH(Track, B, K == 0 ? 0.f : OptionGap, VAlign_Fill);
		if (S && bFillWidth)
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); // equal shares of the row
		}
		Buttons.Add(B);
	}
	ApplySelection();
}

void UMedXRSegmentedControl::SetFillWidth(bool bFill)
{
	if (bFillWidth == bFill)
	{
		return;
	}
	bFillWidth = bFill;
	if (TrackBorder)
	{
		TrackBorder->SetHorizontalAlignment(bFillWidth ? HAlign_Fill : HAlign_Left);
	}
	RebuildOptions();
}

void UMedXRSegmentedControl::SetSelectedIndex(int32 InIndex, bool bBroadcast)
{
	if (!Options.IsValidIndex(InIndex))
	{
		return;
	}
	const bool bChanged = InIndex != SelectedIndex;
	SelectedIndex = InIndex;
	ApplySelection();
	if (bChanged && bBroadcast)
	{
		OnSelectionChanged.Broadcast(SelectedIndex);
		OnSelectionChangedNative.Broadcast(SelectedIndex);
	}
}

void UMedXRSegmentedControl::ApplySelection()
{
	for (int32 K = 0; K < Buttons.Num(); ++K)
	{
		if (!Buttons[K] || Buttons[K]->GetSelected() == (K == SelectedIndex))
		{
			continue;
		}
		if (K == SelectedIndex)
		{
			Buttons[K]->SetIsSelected(true, false);
		}
		else
		{
			// SetIsSelected(false) is a no-op on non-toggleable buttons; ClearSelection always deselects.
			Buttons[K]->ClearSelection();
		}
	}
}
