#include "Widgets/Components/MedXRModuleCard.h"

#include "CommonBorder.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRButtonStyles.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRProgressBars.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

namespace
{
	constexpr float CardWidth = 320.f;
	constexpr float ArtHeight = 140.f;
	constexpr float LiftPx = 8.f;
	constexpr float FocusRingPx = 3.f;
	/** Actions row as laid out in the body: 8 + 16 px above (gap + padding-top) and a 64 px button. */
	constexpr float ActionsRowPx = 8.f + 16.f + 64.f;
}

// ---------------------------------------------------------------------------------------------------------------
UMedXRCardFaceButton::UMedXRCardFaceButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Style = UMedXRButtonStyle_CardFace::StaticClass();
	ClickMethod = EButtonClickMethod::MouseDown; // click on trigger press (see UMedXRButton)
}

bool UMedXRCardFaceButton::Initialize()
{
	// Content-less hit area; the tree must exist before CommonButtonBase wraps it.
	if (!IsTemplate())
	{
		if (!WidgetTree)
		{
			WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
		}
		if (!WidgetTree->RootWidget)
		{
			WidgetTree->RootWidget = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Fill"));
		}
	}
	return Super::Initialize();
}

// ---------------------------------------------------------------------------------------------------------------
UMedXRModuleCardViewModel* UMedXRModuleCard::GetCardViewModel() const
{
	return GetViewModelAs<UMedXRModuleCardViewModel>();
}

void UMedXRModuleCard::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	Root = Make<USizeBox>(Tree, TEXT("Card"));
	Root->SetWidthOverride(CardWidth);
	Tree.RootWidget = Root;

	UOverlay* Layers = Make<UOverlay>(Tree, TEXT("Layers"));
	Root->AddChild(Layers);

	// Hover outline sits outside the card edge (CSS: 0 0 0 3px ink), so its slot extends past the card.
	OuterRing = Make<UBorder>(Tree, TEXT("OuterRing"));
	OuterRing->SetBrush(MedXRStyle::Rounded(FLinearColor::Transparent, Radius::RadiusLg + FocusRingPx, MedXRStyle::Color(EMedXRColor::Ink), FocusRingPx));
	OuterRing->SetVisibility(ESlateVisibility::Collapsed);
	OuterRingSlot = Layers->AddChildToOverlay(OuterRing);
	OuterRingSlot->SetHorizontalAlignment(HAlign_Fill);
	OuterRingSlot->SetVerticalAlignment(VAlign_Fill);
	OuterRingSlot->SetPadding(FMargin(-FocusRingPx));

	Background = Make<UBorder>(Tree, TEXT("Background"));
	Background->SetVisibility(ESlateVisibility::HitTestInvisible);
	BackgroundSlot = Layers->AddChildToOverlay(Background);
	BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
	BackgroundSlot->SetVerticalAlignment(VAlign_Fill);

	Face = Make<UMedXRCardFaceButton>(Tree, TEXT("Face"));
	FaceSlot = Layers->AddChildToOverlay(Face);
	FaceSlot->SetHorizontalAlignment(HAlign_Fill);
	FaceSlot->SetVerticalAlignment(VAlign_Fill);
	Face->OnClicked().AddUObject(this, &UMedXRModuleCard::HandleFaceClicked);
	Face->OnHovered().AddUObject(this, &UMedXRModuleCard::HandleFaceHovered);
	Face->OnUnhovered().AddUObject(this, &UMedXRModuleCard::HandleFaceUnhovered);

	// Content above the hit area; only the action buttons take hits.
	UVerticalBox* Content = Make<UVerticalBox>(Tree, TEXT("Content"));
	Content->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	// Fill: an overlay slot defaults to left/top, which shrank the art well to the art's width.
	if (UOverlaySlot* ContentSlot = Layers->AddChildToOverlay(Content))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Art well: surface-000, 140 px, radius-lg top corners.
	USizeBox* ArtSize = Make<USizeBox>(Tree, TEXT("ArtSize"));
	ArtSize->SetHeightOverride(ArtHeight);
	ArtSize->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddV(Content, ArtSize);
	UCommonBorder* ArtWell = Make<UCommonBorder>(Tree, TEXT("ArtWell"));
	ArtWell->SetStyle(UMedXRBorderStyle_ArtWell::StaticClass());
	ArtWell->SetHorizontalAlignment(HAlign_Center);
	ArtWell->SetVerticalAlignment(VAlign_Center);
	ArtSize->AddChild(ArtWell);

	UOverlay* ArtStack = Make<UOverlay>(Tree, TEXT("ArtStack"));
	ArtWell->AddChild(ArtStack);
	Art = Make<UMedXRIcon>(Tree, TEXT("Art"));
	Art->SetColorToken(EMedXRColor::Bone);
	ArtStack->AddChildToOverlay(Art);

	// "Coming soon" well: 200 x 96, 2 px dashed surface-200, lock icon.
	UOverlay* Soon = Make<UOverlay>(Tree, TEXT("Soon"));
	SoonBox = Soon;
	ArtStack->AddChildToOverlay(Soon);
	UMedXRIcon* Dashed = Make<UMedXRIcon>(Tree, TEXT("SoonDash"));
	{
		FMedXRVectorArt DashArt;
		DashArt.ViewSize = FVector2f(200.f, 96.f);
		DashArt.StrokeWidth = 2.f;
		DashArt.AddRoundRect(FVector2f(1.f, 1.f), FVector2f(198.f, 94.f), Radius::RadiusMd - 1.f, false);
		DashArt.Elements.Last().DashOn = 6.f;
		DashArt.Elements.Last().DashOff = 4.f;
		Dashed->SetCustomArt(DashArt);
	}
	Dashed->SetSize(FVector2D(200.0, 96.0));
	Dashed->SetColorToken(EMedXRColor::Surface200);
	Soon->AddChildToOverlay(Dashed);
	if (UOverlaySlot* S = Soon->AddChildToOverlay(Icon(Tree, TEXT("SoonLock"), EMedXRIcon::Lock, 32.f, EMedXRColor::InkMuted)))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
	}

	// Body: padding 24, gap 8.
	UVerticalBox* Body = Make<UVerticalBox>(Tree, TEXT("Body"));
	Body->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddV(Content, Body)->SetPadding(FMargin(Space::Space6));

	TitleText = Text(Tree, TEXT("Title"), EMedXRTypeStyle::Heading, true);
	AddV(Body, TitleText);

	USizeBox* DescBox = Make<USizeBox>(Tree, TEXT("DescBox"));
	DescBox->SetMinDesiredHeight(84.f);
	DescBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	DescriptionText = Text(Tree, TEXT("Description"), EMedXRTypeStyle::Body, true);
	DescBox->AddChild(DescriptionText);
	AddV(Body, DescBox, Space::Space2);

	UHorizontalBox* Meta = Make<UHorizontalBox>(Tree, TEXT("Meta"));
	Meta->SetVisibility(ESlateVisibility::HitTestInvisible);
	MetaIcon = Icon(Tree, TEXT("MetaIcon"), EMedXRIcon::Clock, 18.f, EMedXRColor::InkMuted);
	AddH(Meta, MetaIcon);
	MetaText = Text(Tree, TEXT("MetaText"), EMedXRTypeStyle::Caption);
	AddH(Meta, MetaText, Space::Space2);
	AddV(Body, Meta, Space::Space2);

	Progress = Make<UMedXRProgressBars>(Tree, TEXT("Progress"));
	Progress->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddV(Body, Progress, Space::Space2 + Space::Space2);

	Actions = Make<UHorizontalBox>(Tree, TEXT("Actions"));
	Actions->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddV(Body, Actions, Space::Space2 + Space::Space4, HAlign_Right);

	RestartButton = Make<UMedXRButton>(Tree, TEXT("Restart"));
	RestartButton->SetVariant(EMedXRButtonVariant::Secondary);
	RestartButton->SetLabel(LOCTEXT("CardRestart", "Restart"));
	RestartButton->OnClicked().AddUObject(this, &UMedXRModuleCard::HandleRestart);
	AddH(Actions, RestartButton);

	StartButton = Make<UMedXRButton>(Tree, TEXT("Start"));
	StartButton->SetVariant(EMedXRButtonVariant::Primary);
	StartButton->SetIcon(EMedXRIcon::Play);
	StartButton->OnClicked().AddUObject(this, &UMedXRModuleCard::HandleStart);
	AddH(Actions, StartButton, Space::Space4);
}

void UMedXRModuleCard::NativeRefresh()
{
	const UMedXRModuleCardViewModel* VM = GetCardViewModel();
	if (!VM || !Root)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	const bool bLocked = VM->GetbLocked();
	const bool bProgress = VM->HasProgress();
	const int32 Steps = VM->GetStepCount();
	const int32 Done = VM->GetStepsDone();

	Art->SetModuleArt(bLocked ? EMedXRModuleArt::None : VM->GetArt());
	Art->SetSize(VM->GetArt() == EMedXRModuleArt::Ventilator ? FVector2D(240.0, 100.0) : FVector2D(220.0, 100.0));
	Show(Art, !bLocked && VM->GetArt() != EMedXRModuleArt::None, ESlateVisibility::HitTestInvisible);
	Show(SoonBox, bLocked || VM->GetArt() == EMedXRModuleArt::None, ESlateVisibility::HitTestInvisible);

	TitleText->SetText(VM->GetTitle());
	DescriptionText->SetText(VM->GetDescription());
	if (bLocked)
	{
		TitleText->SetColorToken(EMedXRColor::InkMuted);
		DescriptionText->SetColorToken(EMedXRColor::InkMuted);
		MetaIcon->SetIcon(EMedXRIcon::Lock);
		MetaText->SetText(LOCTEXT("CardSoon", "Coming soon"));
	}
	else
	{
		TitleText->ClearColorOverride();
		DescriptionText->ClearColorOverride();
		MetaIcon->SetIcon(EMedXRIcon::Clock);
		const FText StepsText = Done > 0
			? FText::Format(LOCTEXT("CardSteps", "{0} of {1} steps"), Done, Steps)
			: LOCTEXT("CardNotStarted", "Not started");
		MetaText->SetText(FText::Format(LOCTEXT("CardMeta", "{0} min · {1}"), VM->GetMinutes(), StepsText));
	}

	Progress->SetProgress(Done, Steps);
	Show(Progress, !bLocked && Steps > 0, ESlateVisibility::HitTestInvisible);

	const bool bSelected = VM->GetbSelected() && !bLocked;
	if (bSelected)
	{
		Actions->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	else
	{
		// Hidden keeps the row's space (constant card height); Collapsed lets the card shrink as in the design.
		Actions->SetVisibility(bReserveActionSpace ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
	}
	Show(RestartButton, bProgress, ESlateVisibility::Visible);
	StartButton->SetLabel(bProgress ? LOCTEXT("CardResume", "Resume") : LOCTEXT("CardStart", "Start"));

	Face->SetIsInteractionEnabled(!bLocked);
	if (bLocked)
	{
		bHovered = false;
	}
	UpdateFrame();
}

void UMedXRModuleCard::UpdateFrame()
{
	const UMedXRModuleCardViewModel* VM = GetCardViewModel();
	const bool bLocked = VM && VM->GetbLocked();
	const bool bSelected = VM && VM->GetbSelected() && !bLocked;
	const bool bHover = bHovered && !bLocked && !bSelected;

	// Selected: 3 px teal inset ring. Otherwise the 2 px surface-200 ring; hover adds the outer ink outline.
	Background->SetBrush(bSelected
		? MedXRStyle::Rounded(MedXRStyle::Color(EMedXRColor::Surface100), MedXRTokens::Radius::RadiusLg, MedXRStyle::Color(EMedXRColor::BrandTeal), 3.f)
		: MedXRStyle::Rounded(MedXRStyle::Color(EMedXRColor::Surface100), MedXRTokens::Radius::RadiusLg, MedXRStyle::Color(EMedXRColor::Surface200), 2.f));
	Show(OuterRing, bHover, ESlateVisibility::HitTestInvisible);

	// With reserved action space, the visible card (frame, ring, hit area) stops above the hidden actions row.
	const float Inset = (bReserveActionSpace && !bSelected) ? ActionsRowPx : 0.f;
	if (BackgroundSlot) BackgroundSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Inset));
	if (FaceSlot) FaceSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Inset));
	if (OuterRingSlot) OuterRingSlot->SetPadding(FMargin(-FocusRingPx, -FocusRingPx, -FocusRingPx, Inset - FocusRingPx));

	Root->SetRenderTranslation(FVector2D(0.0, (bSelected || bHover) ? -LiftPx : 0.0));
}

void UMedXRModuleCard::SetReserveActionSpace(bool bReserve)
{
	if (bReserveActionSpace != bReserve)
	{
		bReserveActionSpace = bReserve;
		Refresh();
	}
}

void UMedXRModuleCard::HandleFaceClicked()
{
	if (UMedXRModuleCardViewModel* VM = GetCardViewModel())
	{
		VM->RequestSelect();
	}
}

void UMedXRModuleCard::HandleFaceHovered()
{
	bHovered = true;
	UpdateFrame();
}

void UMedXRModuleCard::HandleFaceUnhovered()
{
	bHovered = false;
	UpdateFrame();
}

void UMedXRModuleCard::HandleStart()
{
	if (UMedXRModuleCardViewModel* VM = GetCardViewModel())
	{
		VM->RequestStart();
	}
}

void UMedXRModuleCard::HandleRestart()
{
	if (UMedXRModuleCardViewModel* VM = GetCardViewModel())
	{
		VM->RequestRestart();
	}
}

#undef LOCTEXT_NAMESPACE
