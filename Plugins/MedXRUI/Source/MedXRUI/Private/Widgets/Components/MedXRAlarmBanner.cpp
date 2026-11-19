#include "Widgets/Components/MedXRAlarmBanner.h"

#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/MedXRButton.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

void UMedXRAlarmBanner::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	USizeBox* Root = Make<USizeBox>(Tree, TEXT("Banner"));
	Root->SetWidthOverride(520.f);
	Tree.RootWidget = Root;

	Frame = Make<UBorder>(Tree, TEXT("Frame"));
	Frame->SetPadding(FMargin(Space::Space6, Space::Space4));
	Root->AddChild(Frame);

	UHorizontalBox* Row = Make<UHorizontalBox>(Tree, TEXT("Row"));
	Frame->AddChild(Row);

	AlarmIcon = Icon(Tree, TEXT("Icon"), EMedXRIcon::AlertFilled, 32.f, EMedXRColor::Surface000);
	AddH(Row, AlarmIcon, 0.f, VAlign_Top);

	UVerticalBox* Lines = Make<UVerticalBox>(Tree, TEXT("Lines"));
	AddH(Row, Lines, Space::Space4, VAlign_Top)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Title 20/28 bold: body metrics in the bold face. Body 18/24 regular: label metrics, regular, no caps.
	TitleText = Text(Tree, TEXT("Title"), EMedXRTypeStyle::Body, true);
	TitleText->SetTypeface(TEXT("Bold"));
	AddV(Lines, TitleText);
	BodyText = Text(Tree, TEXT("Body"), EMedXRTypeStyle::Label, true);
	BodyText->SetCaps(false);
	BodyText->SetTypeface(TEXT("Regular"));
	AddV(Lines, BodyText);

	SilenceButton = Make<UMedXRButton>(Tree, TEXT("Silence"));
	SilenceButton->SetVariant(EMedXRButtonVariant::Secondary);
	SilenceButton->SetLabel(LOCTEXT("AlarmSilence", "Silence"));
	SilenceButton->OnClicked().AddUObject(this, &UMedXRAlarmBanner::HandleSilence);
	AddH(Row, SilenceButton, Space::Space4, VAlign_Center);
}

void UMedXRAlarmBanner::NativeRefresh()
{
	const UMedXRAlarmViewModel* VM = GetViewModelAs<UMedXRAlarmViewModel>();
	if (!VM || !Frame || VM->GetPriority() == EMedXRAlarmPriority::None)
	{
		bPulsing = false;
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	EMedXRColor TextToken = EMedXRColor::Surface000;
	EMedXRColor TitleToken = EMedXRColor::Surface000;
	switch (VM->GetPriority())
	{
	case EMedXRAlarmPriority::High:
		Fill = MedXRStyle::Color(EMedXRColor::SignalRed);
		AlarmIcon->SetIcon(EMedXRIcon::AlertFilled);
		AlarmIcon->SetAccentToken(EMedXRColor::SignalRed);
		break;
	case EMedXRAlarmPriority::Medium:
		Fill = MedXRStyle::Color(EMedXRColor::SignalAmber);
		AlarmIcon->SetIcon(EMedXRIcon::Alert);
		break;
	default:
		Fill = MedXRStyle::Color(EMedXRColor::Surface200);
		AlarmIcon->SetIcon(EMedXRIcon::Info);
		TextToken = EMedXRColor::Ink;
		TitleToken = EMedXRColor::SignalCyan;
		break;
	}
	AlarmIcon->SetColorToken(TitleToken);
	TitleText->SetColorToken(TitleToken);
	BodyText->SetColorToken(TextToken);
	Frame->SetBrush(MedXRStyle::Rounded(Fill, MedXRTokens::Radius::RadiusMd));

	TitleText->SetText(VM->GetTitle());
	BodyText->SetText(VM->GetBody());
	Show(BodyText, !VM->GetBody().IsEmpty(), ESlateVisibility::HitTestInvisible);

	Show(SilenceButton, VM->GetbCanSilence(), ESlateVisibility::Visible);
	SilenceButton->SetIsEnabled(!VM->GetbSilenced());
	SilenceButton->SetLabel(VM->GetbSilenced() ? LOCTEXT("AlarmSilenced", "Silenced") : LOCTEXT("AlarmSilence", "Silence"));

	const bool bWasPulsing = bPulsing;
	bPulsing = VM->GetPriority() == EMedXRAlarmPriority::High && PulseHz > 0.f;
	if (bPulsing && !bWasPulsing)
	{
		PulseTime = 0.f;
	}
	if (!bPulsing)
	{
		Frame->SetBrushColor(FLinearColor::White);
	}
}

void UMedXRAlarmBanner::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPulsing || !Frame)
	{
		return;
	}
	// Brightness pulse between 70 % and 100 % of the fill; the text stays fully opaque so it is always legible.
	PulseTime += InDeltaTime;
	const float Wave = 0.5f + 0.5f * FMath::Cos(2.f * PI * PulseHz * PulseTime);
	const float Level = FMath::Lerp(0.7f, 1.f, Wave);
	Frame->SetBrushColor(FLinearColor(Level, Level, Level, 1.f));
}

void UMedXRAlarmBanner::HandleSilence()
{
	if (UMedXRAlarmViewModel* VM = GetViewModelAs<UMedXRAlarmViewModel>())
	{
		VM->Silence();
	}
}

#undef LOCTEXT_NAMESPACE
