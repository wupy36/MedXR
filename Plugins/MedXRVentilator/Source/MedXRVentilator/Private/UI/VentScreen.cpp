#include "UI/VentScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/VerticalBox.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "UI/VentScreenViewModel.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/Components/MedXRAlarmBanner.h"
#include "Widgets/Components/MedXRStepCard.h"
#include "Widgets/Components/MedXRVitalReadout.h"
#include "Widgets/Components/MedXRWaveform.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRText.h"
#include "Widgets/Screens/MedXRScreenParts.h"

#define LOCTEXT_NAMESPACE "VentScreen"

using namespace MedXRScreenParts;

namespace VentScreenLayout
{
	using namespace MedXRTokens::Space;
	constexpr float PanelPadding = Space6;
	constexpr float ContentWidth = UVentScreen::WidthPx - 2.f * PanelPadding; // 992
	constexpr float WavePadding = Space4;                                     // the Waveform well's own padding
	constexpr float GraphWidth = ContentWidth - 2.f * WavePadding;           // 960
	constexpr float GraphHeight = 112.f;
	constexpr int32 VitalColumns = 3;
}

void UVentScreen::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens::Space;
	using namespace VentScreenLayout;

	UCommonBorder* Panel = MakeBorder(Tree, TEXT("Panel"), UMedXRBorderStyle_Panel::StaticClass(), FMargin(PanelPadding));
	Tree.RootWidget = MakeFixedWidth(Tree, TEXT("Width"), WidthPx, Panel);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// Title and status.
	UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Head"));
	AddRow(*Column, Head, 0.f);
	TitleText = MakeText(Tree, TEXT("Title"), EMedXRTypeStyle::Heading, LOCTEXT("Title", "Ventilator"));
	AddColumn(*Head, TitleText, 0.f, VAlign_Center, true);
	StatusText = MakeMutedText(Tree, TEXT("Status"), EMedXRTypeStyle::Label);
	AddColumn(*Head, StatusText, Space4, VAlign_Center);

	// Alarm banner, pinned under the title (collapses when there is no alarm).
	Banner = Tree.ConstructWidget<UMedXRAlarmBanner>(UMedXRAlarmBanner::StaticClass(), TEXT("Banner"));
	AddRow(*Column, Banner, Space4, HAlign_Left);

	// Waveforms: pressure above flow, same width, so breaths line up.
	auto MakeWave = [&](const TCHAR* Name, EMedXRWaveChannel Channel, float Gap)
	{
		UMedXRWaveform* W = Tree.ConstructWidget<UMedXRWaveform>(UMedXRWaveform::StaticClass(), Name);
		W->SetChannel(Channel);
		W->SetGraphSize(FVector2D(GraphWidth, GraphHeight));
		AddRow(*Column, W, Gap);
		return W;
	};
	PressureWave = MakeWave(TEXT("Pressure"), EMedXRWaveChannel::Pressure, Space4);
	FlowWave = MakeWave(TEXT("Flow"), EMedXRWaveChannel::Flow, Space2);

	// Vitals: 2 rows x 3, centred.
	Vitals.Reset();
	UHorizontalBox* Row = nullptr;
	for (int32 K = 0; K < 2 * VitalColumns; ++K)
	{
		if (K % VitalColumns == 0)
		{
			Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("VitalRow%d"), K / VitalColumns));
			AddRow(*Column, Row, K == 0 ? Space6 : Space4, HAlign_Center);
		}
		UMedXRVitalReadout* V = Tree.ConstructWidget<UMedXRVitalReadout>(UMedXRVitalReadout::StaticClass(), *FString::Printf(TEXT("Vital%d"), K));
		AddColumn(*Row, V, K % VitalColumns == 0 ? 0.f : Space4, VAlign_Top);
		Vitals.Add(V);
	}

	// Cancel and Confirm, right-aligned (primary on the right, as on the StepCard).
	UHorizontalBox* Actions = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Actions"));
	AddRow(*Column, Actions, Space6);
	AddColumn(*Actions, Tree.ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("ActionsSpacer")), 0.f, VAlign_Center, true);
	CancelButton = MakeButton(Tree, TEXT("Cancel"), EMedXRButtonVariant::Secondary, LOCTEXT("Cancel", "Cancel"), EMedXRIcon::Cross);
	AddColumn(*Actions, CancelButton, 0.f);
	ConfirmButton = MakeButton(Tree, TEXT("Confirm"), EMedXRButtonVariant::Primary, LOCTEXT("Confirm", "Confirm"), EMedXRIcon::Check);
	AddColumn(*Actions, ConfirmButton, Space4);

	CancelButton->OnClicked().AddUObject(this, &UVentScreen::HandleCancel);
	ConfirmButton->OnClicked().AddUObject(this, &UVentScreen::HandleConfirm);
}

void UVentScreen::NativeRefresh()
{
	UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>();

	if (TitleText)
	{
		TitleText->SetText(VM ? VM->GetTitle() : LOCTEXT("Title", "Ventilator"));
	}
	if (StatusText)
	{
		StatusText->SetText(VM ? VM->GetStatus() : FText::GetEmpty());
	}

	// Children keep their own bindings; only (re)assign when the instance changes.
	auto Assign = [](UMedXRView* W, UMedXRViewModel* Sub)
	{
		if (W && W->GetViewModel() != Sub)
		{
			W->SetViewModel(Sub);
		}
	};
	Assign(Banner, VM ? VM->GetAlarm() : nullptr);

	const TArray<UMedXRVitalViewModel*> Subs = VM ? VM->GetVitals() : TArray<UMedXRVitalViewModel*>();
	for (int32 K = 0; K < Vitals.Num(); ++K)
	{
		Assign(Vitals[K], Subs.IsValidIndex(K) ? Subs[K] : nullptr);
	}

	for (UMedXRWaveform* W : { PressureWave.Get(), FlowWave.Get() })
	{
		if (W)
		{
			W->SetSource(VM);
		}
	}

	const bool bPending = VM && VM->CanConfirm();
	for (UMedXRButton* B : { CancelButton.Get(), ConfirmButton.Get() })
	{
		if (B)
		{
			B->SetIsEnabled(bPending);
		}
	}
}

void UVentScreen::HandleConfirm()
{
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		VM->Confirm();
	}
}

void UVentScreen::HandleCancel()
{
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		VM->Cancel();
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void UVentGuidePanel::BuildDefaultTree(UWidgetTree& Tree)
{
	Card = Tree.ConstructWidget<UMedXRStepCard>(UMedXRStepCard::StaticClass(), TEXT("Card"));
	Tree.RootWidget = Card;
}

void UVentGuidePanel::NativeRefresh()
{
	const UMedXRGuideViewModel* Guide = GetViewModelAs<UMedXRGuideViewModel>();
	if (Card)
	{
		UMedXRViewModel* Sub = Guide ? Guide->GetStep() : nullptr;
		if (Card->GetViewModel() != Sub)
		{
			Card->SetViewModel(Sub);
		}
	}
	SetVisibility(Guide && Guide->GetbVisible() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

#undef LOCTEXT_NAMESPACE
