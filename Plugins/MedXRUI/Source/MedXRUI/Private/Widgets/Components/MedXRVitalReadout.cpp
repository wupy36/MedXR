#include "Widgets/Components/MedXRVitalReadout.h"

#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRComponentViewModels.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

namespace
{
	constexpr float RingPx = 3.f;
	constexpr float RowGap = 4.f;
}

void UMedXRVitalReadout::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	USizeBox* Root = Make<USizeBox>(Tree, TEXT("Vital"));
	Root->SetWidthOverride(168.f);
	Tree.RootWidget = Root;

	Frame = Make<UBorder>(Tree, TEXT("Frame"));
	Frame->SetPadding(FMargin(Space::Space4));
	Root->AddChild(Frame);

	UVerticalBox* Column = Make<UVerticalBox>(Tree, TEXT("Column"));
	Frame->AddChild(Column);

	// Head: 16 px bold, label left, tag right.
	UHorizontalBox* Head = Make<UHorizontalBox>(Tree, TEXT("Head"));
	AddV(Column, Head);
	LabelText = Text(Tree, TEXT("Label"), EMedXRTypeStyle::CaptionStrong);
	AddH(Head, LabelText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TagText = Text(Tree, TEXT("Tag"), EMedXRTypeStyle::CaptionStrong);
	TagText->SetText(LOCTEXT("VitalSet", "SET?"));
	AddH(Head, TagText);
	TagIcon = Icon(Tree, TEXT("TagIcon"), EMedXRIcon::Check, 18.f, EMedXRColor::BrandTeal);
	AddH(Head, TagIcon);

	ValueText = Text(Tree, TEXT("Value"), EMedXRTypeStyle::Vital);
	AddV(Column, ValueText, RowGap);
	UnitText = Text(Tree, TEXT("Unit"), EMedXRTypeStyle::Caption);
	AddV(Column, UnitText, RowGap);
	SetpointText = Text(Tree, TEXT("Setpoint"), EMedXRTypeStyle::VitalSmall);
	AddV(Column, SetpointText, RowGap);
}

void UMedXRVitalReadout::SetReserveSetpointSpace(bool bReserve)
{
	if (bReserveSetpointSpace != bReserve)
	{
		bReserveSetpointSpace = bReserve;
		Refresh();
	}
}

void UMedXRVitalReadout::NativeRefresh()
{
	const UMedXRVitalViewModel* VM = GetViewModelAs<UMedXRVitalViewModel>();
	if (!VM || !Frame)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);

	const EMedXRVitalState State = VM->GetState();
	FLinearColor Ring = FLinearColor::Transparent;
	switch (State)
	{
	case EMedXRVitalState::Changed: Ring = MedXRStyle::Color(EMedXRColor::SignalAmber); break;
	case EMedXRVitalState::Alarm:   Ring = MedXRStyle::Color(EMedXRColor::SignalRed); break;
	default: break;
	}
	Frame->SetBrush(MedXRStyle::Rounded(MedXRStyle::Color(EMedXRColor::Surface200), MedXRTokens::Radius::RadiusMd, Ring, Ring.A > 0.f ? RingPx : 0.f));

	LabelText->SetText(VM->GetLabel());
	ValueText->SetText(VM->GetValue());
	UnitText->SetText(VM->GetUnit());
	SetpointText->SetText(VM->GetSetpoint().IsEmpty() ? FText::GetEmpty()
		: FText::Format(LOCTEXT("VitalSetpoint", "set {0}"), VM->GetSetpoint()));
	SetpointText->SetVisibility(!VM->GetSetpoint().IsEmpty() ? ESlateVisibility::HitTestInvisible
		: bReserveSetpointSpace ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);

	// Head colour (label + tag) by state; the value turns red only in alarm.
	switch (State)
	{
	case EMedXRVitalState::Changed:
		LabelText->SetColorToken(EMedXRColor::SignalAmber);
		TagText->SetColorToken(EMedXRColor::SignalAmber);
		break;
	case EMedXRVitalState::Alarm:
		LabelText->SetColorToken(EMedXRColor::SignalRed);
		TagIcon->SetIcon(EMedXRIcon::Alert);
		TagIcon->SetColorToken(EMedXRColor::SignalRed);
		break;
	case EMedXRVitalState::Confirmed:
		LabelText->SetColorToken(EMedXRColor::BrandTeal);
		TagIcon->SetIcon(EMedXRIcon::Check);
		TagIcon->SetColorToken(EMedXRColor::BrandTeal);
		break;
	default:
		LabelText->ClearColorOverride();
		break;
	}
	if (State == EMedXRVitalState::Alarm)
	{
		ValueText->SetColorToken(EMedXRColor::SignalRed);
	}
	else
	{
		ValueText->ClearColorOverride();
	}
	Show(TagText, State == EMedXRVitalState::Changed, ESlateVisibility::HitTestInvisible);
	Show(TagIcon, State == EMedXRVitalState::Alarm || State == EMedXRVitalState::Confirmed, ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
