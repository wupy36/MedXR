#include "UI/VentScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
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
	constexpr float VitalGap = Space4;
	constexpr float VitalWidth = (ContentWidth - (VitalColumns - 1) * VitalGap) / VitalColumns; // 320: the grid spans the screen
	// The full-width banner (title, one-line body, Silence button) measured ~85 px in PIE. Reserved up front so the
	// screen does not grow when the first alarm appears; ReserveHeights() raises it if a banner ever measures taller.
	// Not measured at build time: the body wraps to the arranged width, which a prepass before layout does not know.
	constexpr float BannerReservePx = 96.f; // banner measures ~96 px with one alarm line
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

	// Alarm banner, pinned under the title, full content width. The banner collapses itself when there is no alarm, and
	// an SBox whose child is Collapsed reports zero size (its min height is ignored), so the box holds an always-visible
	// overlay and the banner sits inside that: the slot keeps its height whether or not an alarm is showing.
	Banner = Tree.ConstructWidget<UMedXRAlarmBanner>(UMedXRAlarmBanner::StaticClass(), TEXT("Banner"));
	BannerSlot = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BannerSlot"));
	BannerSlot->SetMinDesiredHeight(BannerReservePx);
	UOverlay* BannerHolder = Tree.ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("BannerHolder"));
	BannerSlot->AddChild(BannerHolder);
	if (UOverlaySlot* S = BannerHolder->AddChildToOverlay(Banner))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Top);
	}
	AddRow(*Column, BannerSlot, Space4);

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

	// Vitals: 2 rows x 3, full width, every tile the same height.
	Vitals.Reset();
	VitalSlots.Reset();
	UHorizontalBox* Row = nullptr;
	for (int32 K = 0; K < 2 * VitalColumns; ++K)
	{
		if (K % VitalColumns == 0)
		{
			Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("VitalRow%d"), K / VitalColumns));
			AddRow(*Column, Row, K == 0 ? Space6 : VitalGap);
		}
		UMedXRVitalReadout* V = Tree.ConstructWidget<UMedXRVitalReadout>(UMedXRVitalReadout::StaticClass(), *FString::Printf(TEXT("Vital%d"), K));
		V->SetReserveSetpointSpace(true); // every tile keeps the "set X" line's height, so VT is not taller
		USizeBox* Tile = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("VitalTile%d"), K));
		Tile->SetWidthOverride(VitalWidth);
		Tile->AddChild(V);
		AddColumn(*Row, Tile, K % VitalColumns == 0 ? 0.f : VitalGap, VAlign_Top);
		Vitals.Add(V);
		VitalSlots.Add(Tile);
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

	ReserveHeights(); // also here: refreshes are frequent, and a C++-only widget may not be ticked

	const bool bPending = VM && VM->CanConfirm();
	for (UMedXRButton* B : { CancelButton.Get(), ConfirmButton.Get() })
	{
		if (B)
		{
			B->SetIsEnabled(bPending);
		}
	}
}

void UVentScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ReserveHeights();
}

void UVentScreen::ReserveHeights()
{
	// Ratchet the banner slot up to the tallest banner seen (desired size is from the last prepass), never down,
	// so a taller banner appearing does not make the layout jump back and forth. Vitals tiles need no ratchet:
	// each readout reserves its setpoint line (SetReserveSetpointSpace).
	if (BannerSlot && Banner && Banner->IsVisible())
	{
		const float H = Banner->GetDesiredSize().Y;
		if (H > BannerSlot->GetMinDesiredHeight())
		{
			BannerSlot->SetMinDesiredHeight(H);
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
