#include "Widgets/Components/MedXRSnapStatus.h"

#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Style/MedXRTokens.h"
#include "Style/MedXRVectorArt.h"
#include "ViewModels/MedXRComponentViewModels.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

namespace
{
	const FVector2D ArtSize(176.0, 80.0);

	/** Bone shapes filled and stroked 10 units: the outline ring drawn under the piece. */
	FMedXRVectorArt MakeRingArt()
	{
		FMedXRVectorArt Ring = MedXRVectorArt::BoneShapes();
		Ring.StrokeWidth = 10.f;
		const int32 Count = Ring.Elements.Num();
		for (int32 K = 0; K < Count; ++K)
		{
			FMedXRVectorElement Stroke = Ring.Elements[K];
			Stroke.bFill = false;
			Stroke.bClosed = true;
			Ring.Elements.Add(MoveTemp(Stroke));
		}
		return Ring;
	}

	/** surface-000 badge disc at the bone's centre with the mark in the accent colour. */
	FMedXRVectorArt MakeBadgeArt(bool bPlaced)
	{
		FMedXRVectorArt Badge;
		Badge.ViewMin = FVector2f(0.f, -2.f);
		Badge.ViewSize = FVector2f(220.f, 100.f);
		Badge.StrokeWidth = 3.f;
		Badge.AddCircle(FVector2f(110.f, 48.f), 18.f, true);
		Badge.AddPath(bPlaced ? TEXT("M102 48.5l5.5 5.5L119 42.5") : TEXT("M103 41l14 14M117 41l-14 14"), false, true);
		return Badge;
	}

	UMedXRIcon* ArtLayer(UWidgetTree& Tree, UOverlay* Stack, FName Name, const FMedXRVectorArt& Art)
	{
		UMedXRIcon* Layer = Make<UMedXRIcon>(Tree, Name);
		Layer->SetCustomArt(Art);
		Layer->SetSize(ArtSize);
		Layer->SetVisibility(ESlateVisibility::HitTestInvisible);
		Stack->AddChildToOverlay(Layer);
		return Layer;
	}
}

void UMedXRSnapStatus::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	USizeBox* Root = Make<USizeBox>(Tree, TEXT("Snap"));
	Root->SetWidthOverride(ArtSize.X);
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	Tree.RootWidget = Root;

	UVerticalBox* Column = Make<UVerticalBox>(Tree, TEXT("Column"));
	Root->AddChild(Column);

	UOverlay* Stack = Make<UOverlay>(Tree, TEXT("Art"));
	AddV(Column, Stack);
	GhostLayer = ArtLayer(Tree, Stack, TEXT("Ghost"), MedXRVectorArt::BoneShapes());
	RingLayer = ArtLayer(Tree, Stack, TEXT("Ring"), MakeRingArt());
	PieceLayer = ArtLayer(Tree, Stack, TEXT("Piece"), MedXRVectorArt::BoneShapes());
	BadgeLayer = ArtLayer(Tree, Stack, TEXT("Badge"), MakeBadgeArt(true));
	BadgeLayer->SetColorToken(EMedXRColor::Surface000);

	UHorizontalBox* Status = Make<UHorizontalBox>(Tree, TEXT("Status"));
	AddV(Column, Status, Space::Space2);
	StatusIcon = Icon(Tree, TEXT("StatusIcon"), EMedXRIcon::Target, 20.f, EMedXRColor::Ink);
	AddH(Status, StatusIcon);
	// 18/24 bold: label metrics without caps.
	StatusText = Text(Tree, TEXT("StatusText"), EMedXRTypeStyle::Label);
	StatusText->SetCaps(false);
	AddH(Status, StatusText, Space::Space2);

	HintText = Text(Tree, TEXT("Hint"), EMedXRTypeStyle::Caption, true);
	AddV(Column, HintText);
}

void UMedXRSnapStatus::NativeRefresh()
{
	const UMedXRSnapViewModel* VM = GetViewModelAs<UMedXRSnapViewModel>();
	if (!VM || !VM->GetbVisible() || !PieceLayer)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);

	const EMedXRSnapState State = VM->GetState();
	const bool bRing = State == EMedXRSnapState::Near || State == EMedXRSnapState::Wrong;
	const bool bBadge = State == EMedXRSnapState::Placed || State == EMedXRSnapState::Wrong;

	Show(GhostLayer, State == EMedXRSnapState::Ghost, ESlateVisibility::HitTestInvisible);
	GhostLayer->SetColor(MedXRStyle::Color(EMedXRColor::InkMuted) * FLinearColor(1.f, 1.f, 1.f, 0.3f));

	Show(RingLayer, bRing, ESlateVisibility::HitTestInvisible);
	RingLayer->SetColorToken(State == EMedXRSnapState::Wrong ? EMedXRColor::SignalRed : EMedXRColor::SignalAmber);

	Show(PieceLayer, State != EMedXRSnapState::Ghost, ESlateVisibility::HitTestInvisible);
	PieceLayer->SetColorToken(State == EMedXRSnapState::Placed ? EMedXRColor::BrandTeal : EMedXRColor::Bone);

	Show(BadgeLayer, bBadge, ESlateVisibility::HitTestInvisible);
	if (bBadge)
	{
		BadgeLayer->SetCustomArt(MakeBadgeArt(State == EMedXRSnapState::Placed));
		BadgeLayer->SetAccentToken(State == EMedXRSnapState::Placed ? EMedXRColor::BrandTeal : EMedXRColor::SignalRed);
	}

	FText Word;
	EMedXRIcon StateIcon = EMedXRIcon::Target;
	EMedXRColor Color = EMedXRColor::Ink;
	switch (State)
	{
	case EMedXRSnapState::Ghost:  Word = LOCTEXT("SnapGhost", "Target");        StateIcon = EMedXRIcon::Target; break;
	case EMedXRSnapState::Held:   Word = LOCTEXT("SnapHeld", "Holding");        StateIcon = EMedXRIcon::Hand; break;
	case EMedXRSnapState::Near:   Word = LOCTEXT("SnapNear", "Almost there");   StateIcon = EMedXRIcon::Alert; Color = EMedXRColor::SignalAmber; break;
	case EMedXRSnapState::Placed: Word = LOCTEXT("SnapPlaced", "Placed");       StateIcon = EMedXRIcon::Check; Color = EMedXRColor::BrandTeal; break;
	case EMedXRSnapState::Wrong:  Word = LOCTEXT("SnapWrong", "Wrong spot");    StateIcon = EMedXRIcon::Cross; Color = EMedXRColor::SignalRed; break;
	}
	StatusIcon->SetIcon(StateIcon);
	StatusIcon->SetColorToken(Color);
	StatusText->SetText(Word);
	StatusText->SetColorToken(Color);

	const FText Label = VM->GetPartLabel().IsEmpty() ? LOCTEXT("SnapDefaultLabel", "Bone") : VM->GetPartLabel();
	HintText->SetText(VM->GetHint().IsEmpty() ? Label : FText::Format(LOCTEXT("SnapHint", "{0} · {1}"), Label, VM->GetHint()));
}

#undef LOCTEXT_NAMESPACE
