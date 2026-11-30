#include "UI/VentG5Widgets.h"

#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Rendering/DrawElements.h"
#include "UI/VentG5Style.h"
#include "UI/VentScreenViewModel.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "VentScreen"

using namespace VentG5;

// =====================================================================================================================
// Readout

void UVentG5Readout::BuildDefaultTree(UWidgetTree& Tree)
{
	Cell = Box(Tree, TEXT("Cell"), FLinearColor::Transparent, 6.f, FMargin(6.f, 1.f, 8.f, 1.f));
	Tree.RootWidget = Cell;

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	Cell->SetContent(Row);

	ValueText = Text(Tree, TEXT("Value"), 40.f, true, Ink(), ETextJustify::Right, FText::FromString(TEXT("--")));
	ValueBox = Sized(Tree, TEXT("ValueBox"), 118.f, -1.f, ValueText);
	AddH(Row, ValueBox, 0.f, false, VAlign_Center);

	UVerticalBox* Names = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Names"));
	AddH(Row, Names, 10.f, true, VAlign_Center);
	LabelText = Text(Tree, TEXT("Label"), 16.f, false, InkLabel());
	AddV(Names, LabelText, 0.f);
	UnitText = Text(Tree, TEXT("Unit"), 13.f, false, InkDim());
	AddV(Names, UnitText, 0.f);

	ApplySize();
}

void UVentG5Readout::SetLarge(bool bInLarge)
{
	bLarge = bInLarge;
	ApplySize();
	Refresh();
}

void UVentG5Readout::ApplySize()
{
	if (ValueBox)
	{
		ValueBox->SetWidthOverride(bLarge ? 118.f : 76.f);
	}
	SetTextLook(LabelText, bLarge ? 16.f : 13.f, false, InkLabel());
	SetTextLook(UnitText, bLarge ? 13.f : 11.f, false, InkDim());
}

void UVentG5Readout::NativeRefresh()
{
	const UMedXRVitalViewModel* VM = GetViewModelAs<UMedXRVitalViewModel>();
	const EMedXRVitalState State = VM ? VM->GetState() : EMedXRVitalState::Normal;
	if (ValueText)
	{
		ValueText->SetText(VM ? VM->GetValue() : FText::FromString(TEXT("--")));
		// Measured values stay white: pending settings show on the round control buttons, as on the G5.
		SetTextLook(ValueText, bLarge ? 40.f : 22.f, true, Ink());
	}
	if (LabelText) LabelText->SetText(VM ? VM->GetLabel() : FText::GetEmpty());
	if (UnitText)  UnitText->SetText(VM ? VM->GetUnit() : FText::GetEmpty());
	if (Cell)
	{
		// The G5 highlights the parameter that is in alarm.
		Cell->SetBrush(Rounded(State == EMedXRVitalState::Alarm ? AlarmHigh() : FLinearColor::Transparent, 6.f));
	}
}

// =====================================================================================================================
// Touchable control

namespace VentG5Look
{
	/** Transparent at rest, a light wash when hovered, darker when pressed: drawn over the control's own fill. */
	FButtonStyle Overlay(float Radius)
	{
		FButtonStyle S;
		S.SetNormal(Rounded(FLinearColor::Transparent, Radius));
		S.SetHovered(Rounded(FLinearColor(1.f, 1.f, 1.f, 0.16f), Radius));
		S.SetPressed(Rounded(FLinearColor(0.f, 0.f, 0.f, 0.22f), Radius));
		S.SetDisabled(Rounded(FLinearColor::Transparent, Radius));
		S.SetNormalPadding(FMargin(0.f));
		S.SetPressedPadding(FMargin(0.f));
		return S;
	}
}

void UVentG5Control::BuildDefaultTree(UWidgetTree& Tree)
{
	Disc = Box(Tree, TEXT("Disc"), Control(), Radius(), FMargin(0.f), ControlEdge(), 2.f);
	SizeBox = Sized(Tree, TEXT("Size"), W, H, Disc);
	Tree.RootWidget = SizeBox;

	Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Touch"));
	Button->SetStyle(VentG5Look::Overlay(Radius()));
	Disc->SetContent(Button);
	Button->OnClicked.AddDynamic(this, &UVentG5Control::HandleClicked);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	if (UButtonSlot* S = Cast<UButtonSlot>(Button->AddChild(Column)))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(2.f));
	}
	ValueText = Text(Tree, TEXT("Value"), 24.f, true, Ink(), ETextJustify::Center, FText::FromString(TEXT("--")));
	AddV(Column, ValueText, 0.f, false, HAlign_Center);
	LabelText = Text(Tree, TEXT("Label"), 12.f, false, Ink(), ETextJustify::Center);
	AddV(Column, LabelText, -2.f, false, HAlign_Center);
	UnitText = Text(Tree, TEXT("Unit"), 10.f, false, InkLabel(), ETextJustify::Center);
	AddV(Column, UnitText, 0.f, false, HAlign_Center);
}

void UVentG5Control::SetShape(bool bInRound, float InW, float InH)
{
	bRound = bInRound;
	W = InW;
	H = bInRound ? InW : InH;
	ApplyShape();
	Refresh();
}

void UVentG5Control::ApplyShape()
{
	if (SizeBox)
	{
		SizeBox->SetWidthOverride(W);
		SizeBox->SetHeightOverride(H);
	}
	if (Button)
	{
		Button->SetStyle(VentG5Look::Overlay(Radius()));
	}
}

void UVentG5Control::NativeRefresh()
{
	const UMedXRVitalViewModel* VM = GetViewModelAs<UMedXRVitalViewModel>();
	const UVentItemViewModel* Item = Cast<UVentItemViewModel>(VM);
	const EMedXRVitalState State = VM ? VM->GetState() : EMedXRVitalState::Normal;
	const bool bPending = State == EMedXRVitalState::Changed;
	const bool bSelected = Item && Item->GetbSelected();
	const bool bAvailable = !Item || Item->GetbAvailable();
	const float ValuePx = bRound ? 24.f : FMath::Min(24.f, H * 0.4f);
	if (ValueText) ValueText->SetText(VM ? VM->GetValue() : FText::FromString(TEXT("--")));
	if (LabelText) LabelText->SetText(VM ? VM->GetLabel() : FText::GetEmpty());
	if (UnitText)  UnitText->SetText(VM ? VM->GetUnit() : FText::GetEmpty());
	SetTextLook(ValueText, ValuePx, true, bPending ? PendingInk() : Ink());
	SetTextLook(LabelText, 12.f, false, bPending ? PendingInk() : Ink());
	SetTextLook(UnitText, 10.f, false, bPending ? PendingInk() : InkLabel());
	if (Disc)
	{
		FLinearColor Edge = ControlEdge();
		float EdgeW = 2.f;
		if (bSelected)                                  { Edge = Ink(); EdgeW = 5.f; }
		else if (State == EMedXRVitalState::Confirmed)  { Edge = Confirmed(); EdgeW = 4.f; }
		Disc->SetBrush(Rounded(bPending ? Pending() : (bSelected ? PillActive() : Control()), Radius(), Edge, EdgeW));
	}
	if (Button)
	{
		Button->SetIsEnabled(bAvailable && Item != nullptr);
	}
	SetRenderOpacity(bAvailable ? 1.f : 0.35f);
}

void UVentG5Control::HandleClicked()
{
	const UVentItemViewModel* Item = GetViewModelAs<UVentItemViewModel>();
	OnPressed.Broadcast(Item ? Item->ItemId : VentItem::None);
}

// =====================================================================================================================
// Text button

void UVentG5Button::BuildDefaultTree(UWidgetTree& Tree)
{
	Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button"));
	SizeBox = Sized(Tree, TEXT("Size"), -1.f, -1.f, Button);
	Tree.RootWidget = SizeBox;
	LabelText = Text(Tree, TEXT("Label"), FontPx, true, Ink(), ETextJustify::Center);
	LabelText->SetAutoWrapText(true);
	if (UButtonSlot* S = Cast<UButtonSlot>(Button->AddChild(LabelText)))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(4.f, 2.f));
	}
	Button->OnClicked.AddDynamic(this, &UVentG5Button::HandleClicked);
	ApplyLook();
}

void UVentG5Button::Setup(int32 InId, const FText& InLabel, float InW, float InH, float InFontPx)
{
	Id = InId;
	FontPx = InFontPx;
	if (SizeBox)
	{
		if (InW > 0.f) SizeBox->SetWidthOverride(InW);
		if (InH > 0.f) SizeBox->SetHeightOverride(InH);
	}
	SetLabel(InLabel);
	ApplyLook();
}

void UVentG5Button::SetLabel(const FText& InLabel)
{
	if (LabelText)
	{
		LabelText->SetText(InLabel);
	}
}

void UVentG5Button::SetActive(bool bInActive)
{
	if (bActive != bInActive)
	{
		bActive = bInActive;
		ApplyLook();
	}
}

void UVentG5Button::SetPending(bool bInPending)
{
	if (bPending != bInPending)
	{
		bPending = bInPending;
		ApplyLook();
	}
}

void UVentG5Button::SetButtonEnabled(bool bInEnabled)
{
	if (Button)
	{
		Button->SetIsEnabled(bInEnabled);
	}
}

void UVentG5Button::ApplyLook()
{
	if (Button)
	{
		const FLinearColor Fill = bPending ? Pending() : (bActive ? PillActive() : Pill());
		const FLinearColor Edge = bActive ? Ink() : PillEdge();
		Button->SetStyle(ButtonStyle(Fill, Edge, 6.f));
	}
	SetTextLook(LabelText, FontPx, true, bPending ? PendingInk() : Ink());
}

void UVentG5Button::HandleClicked()
{
	OnPressed.Broadcast(Id);
}

// =====================================================================================================================
// Alarm bar

void UVentG5AlarmBar::BuildDefaultTree(UWidgetTree& Tree)
{
	Bar = Box(Tree, TEXT("Bar"), WellBg(), 6.f, FMargin(12.f, 3.f, 6.f, 3.f));
	Tree.RootWidget = Bar;

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	Bar->SetContent(Row);

	UVerticalBox* Texts = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Texts"));
	AddH(Row, Texts, 0.f, true, VAlign_Center);
	TitleText = Text(Tree, TEXT("Title"), 18.f, true, Ink());
	TitleText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddV(Texts, TitleText, 0.f);
	BodyText = Text(Tree, TEXT("Body"), 13.f, false, Ink());
	BodyText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddV(Texts, BodyText, 0.f);

	SilenceButton = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Silence"));
	SilenceButton->SetStyle(ButtonStyle(Pill(), PillEdge(), 6.f));
	SilenceText = Text(Tree, TEXT("SilenceLabel"), 15.f, true, Ink(), ETextJustify::Center, LOCTEXT("Silence", "Silence"));
	if (UButtonSlot* S = Cast<UButtonSlot>(SilenceButton->AddChild(SilenceText)))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
	}
	AddH(Row, Sized(Tree, TEXT("SilenceSize"), 118.f, 40.f, SilenceButton), 8.f, false, VAlign_Center);
	SilenceButton->OnClicked.AddDynamic(this, &UVentG5AlarmBar::HandleSilence);
}

void UVentG5AlarmBar::NativeRefresh()
{
	const UMedXRAlarmViewModel* VM = GetViewModelAs<UMedXRAlarmViewModel>();
	const bool bShow = VM && !VM->GetTitle().IsEmpty();
	const EMedXRAlarmPriority P = VM ? VM->GetPriority() : EMedXRAlarmPriority::None;

	FLinearColor Fill = WellBg(), InkColor = Ink();
	if (bShow)
	{
		switch (P)
		{
		case EMedXRAlarmPriority::High:   Fill = AlarmHigh(); break;
		case EMedXRAlarmPriority::Medium:
		case EMedXRAlarmPriority::Low:    Fill = AlarmMedium(); InkColor = AlarmInkDark(); break;
		default:                          Fill = PillActive(); break; // advisory
		}
	}
	if (Bar)
	{
		Bar->SetBrush(Rounded(Fill, 6.f, bShow ? FLinearColor::Transparent : WellEdge(), bShow ? 0.f : 1.f));
	}
	if (TitleText)
	{
		TitleText->SetText(bShow ? VM->GetTitle() : FText::GetEmpty());
		TitleText->SetColorAndOpacity(FSlateColor(InkColor));
	}
	if (BodyText)
	{
		BodyText->SetText(bShow ? VM->GetBody() : FText::GetEmpty());
		BodyText->SetColorAndOpacity(FSlateColor(InkColor));
	}
	if (SilenceButton)
	{
		const bool bCan = bShow && VM->GetbCanSilence();
		SilenceButton->SetVisibility(bCan ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		SilenceButton->SetIsEnabled(bCan && !VM->GetbSilenced());
		if (SilenceText)
		{
			SilenceText->SetText(VM && VM->GetbSilenced() ? LOCTEXT("Silenced", "Silenced") : LOCTEXT("Silence", "Silence"));
		}
	}
}

void UVentG5AlarmBar::HandleSilence()
{
	if (UMedXRAlarmViewModel* VM = GetViewModelAs<UMedXRAlarmViewModel>())
	{
		VM->Silence();
	}
}

// =====================================================================================================================
// Waveform graph

namespace VentG5Paint
{
	bool Drawable(const TArray<FVector2f>& Points)
	{
		if (Points.Num() < 2)
		{
			return false;
		}
		for (int32 K = 1; K < Points.Num(); ++K)
		{
			if (!Points[K].Equals(Points[0], 0.01f))
			{
				return true; // zero-length lines make empty render batches (RHI assert)
			}
		}
		return false;
	}

	void Line(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness)
	{
		if (Drawable(Points))
		{
			FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
		}
	}

	void Label(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FString& Str, float X, float Y, float Px, bool bBold, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(FVector2f(200.f, Px * 1.4f), FSlateLayoutTransform(FVector2f(X, Y))),
			Str, Font(Px, bBold), ESlateDrawEffect::None, Color);
	}
}

class SVentG5Graph : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SVentG5Graph) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, TWeakObjectPtr<UVentG5Graph> InOwner)
	{
		Owner = InOwner;
		ForceVolatile(true); // live data
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool) const override
	{
		using namespace VentG5Paint;
		const UVentG5Graph* Graph = Owner.Get();
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		if (!Graph || Size.X < 60.f || Size.Y < 40.f)
		{
			return LayerId;
		}
		const float A = InWidgetStyle.GetColorAndOpacityTint().A;
		if (Graph->GetLoop() != 0)
		{
			return PaintLoop(*Graph, Geometry, Out, LayerId, A);
		}
		const EMedXRWaveChannel Channel = Graph->GetChannel();
		const FLinearColor Trace = (Channel == EMedXRWaveChannel::Flow ? TraceFlow() : Channel == EMedXRWaveChannel::Volume ? TraceVolume() : TracePaw()).CopyWithNewOpacity(A);

		// Plot area: scale labels on the left, the channel name above.
		const float X0 = 40.f, X1 = Size.X - 8.f, Y0 = 24.f, Y1 = Size.Y - 8.f;

		Data.Points.Reset();
		const IMedXRWaveformSource* Source = Graph->GetSource();
		const bool bData = Source && Source->GetWaveformData(Channel, Data);
		if (!bData)
		{
			// Default scales, so the empty graph still reads like the device.
			Data.MinValue = Channel == EMedXRWaveChannel::Flow ? -60.f : 0.f;
			Data.MaxValue = Channel == EMedXRWaveChannel::Flow ? 60.f : Channel == EMedXRWaveChannel::Volume ? 600.f : 40.f;
			Data.Baseline = Channel == EMedXRWaveChannel::Pressure ? 5.f : 0.f;
		}
		const float Range = FMath::Max(Data.MaxValue - Data.MinValue, KINDA_SMALL_NUMBER);
		auto MapY = [&](float V) { return Y1 - (FMath::Clamp(V, Data.MinValue, Data.MaxValue) - Data.MinValue) / Range * (Y1 - Y0); };

		// Grid: quarters across, one line per second down (the buffer is a few seconds wide).
		const FLinearColor GridColor = Grid().CopyWithNewOpacity(A);
		for (int32 K = 0; K <= 4; ++K)
		{
			const float Y = FMath::Lerp(Y0, Y1, K / 4.f);
			Line(Out, LayerId, Geometry, { FVector2f(X0, Y), FVector2f(X1, Y) }, GridColor, 1.f);
		}
		for (int32 K = 0; K <= 6; ++K)
		{
			const float X = FMath::Lerp(X0, X1, K / 6.f);
			Line(Out, LayerId, Geometry, { FVector2f(X, Y0), FVector2f(X, Y1) }, GridColor, 1.f);
		}
		const float BaseY = MapY(Data.Baseline);
		Line(Out, LayerId, Geometry, { FVector2f(X0, BaseY), FVector2f(X1, BaseY) }, InkDim().CopyWithNewOpacity(A), 1.5f);

		// Name and unit, and the scale.
		const TCHAR* Name = Channel == EMedXRWaveChannel::Flow ? TEXT("Flow") : Channel == EMedXRWaveChannel::Volume ? TEXT("Volume") : TEXT("Paw");
		const TCHAR* Unit = Channel == EMedXRWaveChannel::Flow ? TEXT("l/min") : Channel == EMedXRWaveChannel::Volume ? TEXT("ml") : TEXT("cmH2O");
		Label(Out, LayerId + 1, Geometry, Name, X0 + 4.f, 3.f, 14.f, true, Trace);
		Label(Out, LayerId + 1, Geometry, Unit, X0 + 4.f + (Channel == EMedXRWaveChannel::Pressure ? 34.f : Channel == EMedXRWaveChannel::Flow ? 38.f : 60.f), 5.f, 11.f, false, InkLabel().CopyWithNewOpacity(A));
		const FLinearColor ScaleInk = InkLabel().CopyWithNewOpacity(A);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Data.MaxValue), 4.f, Y0 - 7.f, 11.f, false, ScaleInk);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Data.MinValue), 4.f, Y1 - 9.f, 11.f, false, ScaleInk);
		if (Channel == EMedXRWaveChannel::Flow)
		{
			Label(Out, LayerId + 1, Geometry, TEXT("0"), 4.f, BaseY - 8.f, 11.f, false, ScaleInk);
		}

		if (bData && Data.Points.Num() >= 2)
		{
			TArray<FVector2f> Points;
			Points.Reserve(Data.Points.Num());
			for (const FVector2f& P : Data.Points)
			{
				Points.Add(FVector2f(FMath::Lerp(X0, X1, FMath::Clamp(P.X, 0.f, 1.f)), MapY(P.Y)));
			}
			Line(Out, LayerId + 2, Geometry, MoveTemp(Points), Trace, 2.5f);
		}
		return LayerId + 2;
	}

protected:
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(400.0, 150.0); }

private:
	/** A P-V loop (x Paw, y volume) or F-V loop (x volume, y flow): the breath before faded, the current one bright. */
	int32 PaintLoop(const UVentG5Graph& Graph, const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId, float A) const
	{
		using namespace VentG5Paint;
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		const bool bPV = Graph.GetLoop() == 1;
		const float X0 = 40.f, X1 = Size.X - 10.f, Y0 = 24.f, Y1 = Size.Y - 22.f;

		FVector2f Min(0.f, bPV ? 0.f : -60.f), Max(bPV ? 40.f : 600.f, bPV ? 600.f : 60.f);
		const UVentScreenViewModel* VM = Cast<UVentScreenViewModel>(Graph.GetSourceObject());
		const bool bData = VM && VM->GetLoopData(bPV, Current, Previous, Min, Max);
		const FVector2f Span(FMath::Max(Max.X - Min.X, KINDA_SMALL_NUMBER), FMath::Max(Max.Y - Min.Y, KINDA_SMALL_NUMBER));
		auto Map = [&](const FVector2f& P)
		{
			return FVector2f(FMath::Lerp(X0, X1, FMath::Clamp((P.X - Min.X) / Span.X, 0.f, 1.f)),
				FMath::Lerp(Y1, Y0, FMath::Clamp((P.Y - Min.Y) / Span.Y, 0.f, 1.f)));
		};

		const FLinearColor GridColor = Grid().CopyWithNewOpacity(A);
		for (int32 K = 0; K <= 4; ++K)
		{
			const float Y = FMath::Lerp(Y0, Y1, K / 4.f);
			const float X = FMath::Lerp(X0, X1, K / 4.f);
			Line(Out, LayerId, Geometry, { FVector2f(X0, Y), FVector2f(X1, Y) }, GridColor, 1.f);
			Line(Out, LayerId, Geometry, { FVector2f(X, Y0), FVector2f(X, Y1) }, GridColor, 1.f);
		}
		if (!bPV) // zero flow
		{
			const float Zero = Map(FVector2f(Min.X, 0.f)).Y;
			Line(Out, LayerId, Geometry, { FVector2f(X0, Zero), FVector2f(X1, Zero) }, InkDim().CopyWithNewOpacity(A), 1.5f);
		}

		const FLinearColor Trace = (bPV ? TracePaw() : TraceFlow()).CopyWithNewOpacity(A);
		const FLinearColor Ink2 = InkLabel().CopyWithNewOpacity(A);
		Label(Out, LayerId + 1, Geometry, bPV ? TEXT("P-V loop") : TEXT("F-V loop"), X0 + 4.f, 3.f, 14.f, true, Trace);
		Label(Out, LayerId + 1, Geometry, bPV ? TEXT("y: Volume ml   x: Paw cmH2O") : TEXT("y: Flow l/min   x: Volume ml"), X0 + 90.f, 5.f, 11.f, false, Ink2);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Max.Y), 4.f, Y0 - 7.f, 11.f, false, Ink2);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Min.Y), 4.f, Y1 - 9.f, 11.f, false, Ink2);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Min.X), X0 - 4.f, Y1 + 3.f, 11.f, false, Ink2);
		Label(Out, LayerId + 1, Geometry, FString::Printf(TEXT("%.0f"), Max.X), X1 - 26.f, Y1 + 3.f, 11.f, false, Ink2);

		if (bData)
		{
			auto Draw = [&](const TArray<FVector2f>& Src, const FLinearColor& Color, float Thickness, int32 Layer)
			{
				TArray<FVector2f> Pts;
				Pts.Reserve(Src.Num());
				for (const FVector2f& P : Src)
				{
					Pts.Add(Map(P));
				}
				Line(Out, Layer, Geometry, MoveTemp(Pts), Color, Thickness);
			};
			Draw(Previous, Trace.CopyWithNewOpacity(0.35f * A), 2.f, LayerId + 1);
			Draw(Current, Trace, 2.5f, LayerId + 2);
		}
		return LayerId + 2;
	}

	TWeakObjectPtr<UVentG5Graph> Owner;
	mutable FMedXRWaveformData Data;
	mutable TArray<FVector2f> Current;
	mutable TArray<FVector2f> Previous;
};

void UVentG5Graph::SetSource(UObject* InSource)
{
	Source = (InSource && InSource->Implements<UMedXRWaveformSource>()) ? InSource : nullptr;
}

void UVentG5Graph::SetChannel(EMedXRWaveChannel InChannel)
{
	Channel = InChannel;
}

TSharedRef<SWidget> UVentG5Graph::RebuildWidget()
{
	MyGraph = SNew(SVentG5Graph, this);
	return MyGraph.ToSharedRef();
}

void UVentG5Graph::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyGraph.Reset();
}

// =====================================================================================================================
// Dynamic Lung

class SVentDynamicLung : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SVentDynamicLung) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, TWeakObjectPtr<UVentDynamicLung> InOwner)
	{
		Owner = InOwner;
		ForceVolatile(true); // breathes every frame
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool) const override
	{
		using namespace VentG5Paint;
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		if (Size.X < 40.f || Size.Y < 40.f)
		{
			return LayerId;
		}
		const float A = InWidgetStyle.GetColorAndOpacityTint().A;

		FVentDynamicLungState S;
		const UVentDynamicLung* W = Owner.Get();
		const UVentScreenViewModel* VM = W ? W->GetScreenViewModel() : nullptr;
		if (VM)
		{
			VM->GetDynamicLung(S);
		}
		else
		{
			S.bActive = true; // editor preview: a healthy lung at rest
		}

		const bool bColour = S.bActive && !S.bDisconnected;
		const float Vol = FMath::Clamp(S.VolumeFraction, 0.f, 1.6f);
		const float SizeK = FMath::Clamp(0.72f + 0.28f * S.ComplianceFactor, 0.6f, 1.12f) * (S.bDisconnected ? 0.85f : 1.f);
		const float W2 = Size.X * 0.5f;
		const float Wl = FMath::Min(Size.X * 0.30f * SizeK * (1.f + 0.16f * Vol), Size.X * 0.44f);
		const float Hl = FMath::Min(Size.Y * 0.70f * SizeK * (1.f + 0.10f * Vol), Size.Y * 0.84f);
		const float Y0 = Size.Y * 0.14f;
		const float Gap = Size.X * 0.045f;

		const FLinearColor TopFill = bColour ? FMath::Lerp(Hex(TEXT("F2A9B9")), Hex(TEXT("FFC7D3")), FMath::Min(Vol, 1.f)) : Hex(TEXT("8A97B8"));
		const FLinearColor BottomFill = bColour ? FMath::Lerp(Hex(TEXT("D9758F")), Hex(TEXT("EE8FA6")), FMath::Min(Vol, 1.f)) : Hex(TEXT("66749A"));
		const FLinearColor EdgeColor = (bColour ? Hex(TEXT("FFE1E8")) : Hex(TEXT("B8C2DC"))).CopyWithNewOpacity(A);

		// Medial and lateral edge of a lobe at t (0 apex .. 1 base), as distances from the midline gap.
		auto Edges = [&](float T, float& Med, float& Lat)
		{
			const float Apex = FMath::Sin(FMath::Clamp(T / 0.34f, 0.f, 1.f) * UE_HALF_PI); // rounded apex
			const float Dome = FMath::Pow(FMath::Max(0.f, (T - 0.62f) / 0.38f), 1.6f); // diaphragm: the base rises towards the heart
			Med = Wl * (0.40f * (1.f - Apex) + 0.55f * Dome);
			Lat = Wl * (0.40f + 0.60f * (0.25f + 0.75f * FMath::Sin(FMath::Clamp(T / 0.9f, 0.f, 1.f) * UE_HALF_PI)) * Apex);
			Lat = FMath::Max(Lat, Med + 0.5f);
		};

		// Lobes: scanline fill (lighter at the apex) and an outline.
		for (const float Side : { -1.f, 1.f })
		{
			const float Xm = W2 + Side * Gap;
			constexpr float Step = 3.f;
			for (float Y = Y0; Y <= Y0 + Hl; Y += Step)
			{
				const float T = (Y - Y0) / Hl;
				float Med, Lat;
				Edges(T, Med, Lat);
				const FLinearColor Fill = FMath::Lerp(TopFill, BottomFill, T).CopyWithNewOpacity(A);
				Line(Out, LayerId, Geometry, { FVector2f(Xm + Side * Med, Y), FVector2f(Xm + Side * Lat, Y) }, Fill, Step + 0.8f);
			}
			TArray<FVector2f> Outline;
			constexpr int32 N = 40;
			for (int32 K = 0; K <= N; ++K) // down the medial edge
			{
				const float T = static_cast<float>(K) / N;
				float Med, Lat;
				Edges(T, Med, Lat);
				Outline.Add(FVector2f(Xm + Side * Med, Y0 + T * Hl));
			}
			for (int32 K = N; K >= 0; --K) // back up the lateral edge
			{
				const float T = static_cast<float>(K) / N;
				float Med, Lat;
				Edges(T, Med, Lat);
				Outline.Add(FVector2f(Xm + Side * Lat, Y0 + T * Hl));
			}
			Line(Out, LayerId + 1, Geometry, MoveTemp(Outline), EdgeColor, 2.f);
		}

		// Airways: white when resistance is normal, amber then red as it rises.
		const float RK = FMath::Clamp((S.ResistanceFactor - 1.f) / 2.f, 0.f, 1.f); // R 10 -> 0, R 30 -> 1
		FLinearColor Airway = RK < 0.5f ? FMath::Lerp(Hex(TEXT("EAF2FF")), Pending(), RK * 2.f) : FMath::Lerp(Pending(), AlarmHigh(), (RK - 0.5f) * 2.f);
		if (!bColour)
		{
			Airway = Hex(TEXT("C9D1E6"));
		}
		Airway = Airway.CopyWithNewOpacity(A);
		const FLinearColor AirwayShadow = Hex(TEXT("3A5BB8")).CopyWithNewOpacity(A);
		const float Th = FMath::Max(2.f, Size.X * 0.022f) * (1.f + 0.35f * RK);

		auto P = [&](float Side, float FX, float FY) { return FVector2f(W2 + Side * (Gap + Wl * FX), Y0 + Hl * FY); };
		auto Airway2 = [&](TArray<FVector2f> Pts, float Thickness)
		{
			TArray<FVector2f> Copy = Pts;
			Line(Out, LayerId + 2, Geometry, MoveTemp(Copy), AirwayShadow, Thickness + 2.5f);
			Line(Out, LayerId + 3, Geometry, MoveTemp(Pts), Airway, Thickness);
		};
		const FVector2f Carina(W2, Y0 + Hl * 0.14f);
		Airway2({ FVector2f(W2, Size.Y * 0.03f), Carina }, Th * 1.6f);
		for (const float Side : { -1.f, 1.f })
		{
			const FVector2f Main = P(Side, 0.36f, 0.30f);
			Airway2({ Carina, Main }, Th * 1.25f);
			Airway2({ Main, P(Side, 0.55f, 0.14f) }, Th * 0.8f);            // upper lobe
			const FVector2f Lower = P(Side, 0.48f, 0.52f);
			Airway2({ Main, Lower }, Th);
			Airway2({ Lower, P(Side, 0.34f, 0.78f) }, Th * 0.6f);
			Airway2({ Lower, P(Side, 0.76f, 0.70f) }, Th * 0.6f);
			Airway2({ Main, P(Side, 0.80f, 0.36f) }, Th * 0.6f);            // to the lateral segments
		}

		if (S.bDisconnected)
		{
			Label(Out, LayerId + 4, Geometry, TEXT("Disconnected"), W2 - 46.f, Size.Y - 22.f, 14.f, true, AlarmHigh().CopyWithNewOpacity(A));
		}
		else if (S.bSpontaneous)
		{
			Label(Out, LayerId + 4, Geometry, TEXT("Spontaneous"), W2 - 42.f, Size.Y - 22.f, 14.f, true, Confirmed().CopyWithNewOpacity(A));
		}
		return LayerId + 4;
	}

protected:
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(280.0, 180.0); }

private:
	TWeakObjectPtr<UVentDynamicLung> Owner;
};

void UVentDynamicLung::SetScreenViewModel(UVentScreenViewModel* InViewModel)
{
	ViewModel = InViewModel;
}

TSharedRef<SWidget> UVentDynamicLung::RebuildWidget()
{
	MyLung = SNew(SVentDynamicLung, this);
	return MyLung.ToSharedRef();
}

void UVentDynamicLung::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyLung.Reset();
}

// =====================================================================================================================
// Vent Status

class SVentStatusPanel : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SVentStatusPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, TWeakObjectPtr<UVentStatusPanel> InOwner)
	{
		Owner = InOwner;
		ForceVolatile(true);
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool) const override
	{
		using namespace VentG5Paint;
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		if (Size.X < 120.f || Size.Y < 100.f)
		{
			return LayerId;
		}
		const float A = InWidgetStyle.GetColorAndOpacityTint().A;
		FVentStatusState S;
		const UVentStatusPanel* W = Owner.Get();
		if (const UVentScreenViewModel* VM = W ? W->GetScreenViewModel() : nullptr)
		{
			VM->GetVentStatus(S);
		}
		else
		{
			S.Groups[0] = FText::FromString(TEXT("Oxygenation"));
			S.Groups[1] = FText::FromString(TEXT("CO2 elimination"));
			S.Groups[2] = FText::FromString(TEXT("Patient activity"));
		}

		const FLinearColor Ink2 = InkLabel().CopyWithNewOpacity(A);
		const FLinearColor Zone = Hex(TEXT("2E9E5B")).CopyWithNewOpacity(A);
		const FLinearColor Bar = Hex(TEXT("1B3A8F")).CopyWithNewOpacity(A);
		const float Top = 38.f, Bottom = Size.Y - 34.f;
		const float ColW = Size.X / FVentStatusState::Count;
		const float BarW = FMath::Min(16.f, ColW * 0.3f);

		// Group titles and dividers.
		for (int32 G = 0; G < 3; ++G)
		{
			Label(Out, LayerId + 1, Geometry, S.Groups[G].ToString(), G * 2 * ColW + 4.f, 2.f, 11.f, true, Ink2);
			if (G > 0)
			{
				Line(Out, LayerId, Geometry, { FVector2f(G * 2 * ColW, 4.f), FVector2f(G * 2 * ColW, Size.Y - 4.f) }, WellEdge().CopyWithNewOpacity(A), 1.f);
			}
		}

		for (int32 K = 0; K < FVentStatusState::Count; ++K)
		{
			const FVentStatusIndicator& I = S.Indicators[K];
			const float Cx = (K + 0.5f) * ColW;
			auto YAt = [&](float F) { return FMath::Lerp(Bottom, Top, FMath::Clamp(F, 0.f, 1.f)); };

			Line(Out, LayerId, Geometry, { FVector2f(Cx, Top), FVector2f(Cx, Bottom) }, Bar, BarW);
			Line(Out, LayerId + 1, Geometry, { FVector2f(Cx, YAt(I.ZoneLow)), FVector2f(Cx, YAt(I.ZoneHigh)) }, Zone, BarW);
			if (I.bValid)
			{
				const float Y = YAt(I.Fraction);
				const FLinearColor Mark = (I.bInZone ? Ink() : Pending()).CopyWithNewOpacity(A);
				Line(Out, LayerId + 2, Geometry, { FVector2f(Cx - BarW, Y), FVector2f(Cx + BarW, Y) }, Mark, 4.f);
			}
			Label(Out, LayerId + 2, Geometry, I.Label.ToString(), Cx - ColW * 0.45f, 18.f, 11.f, false, Ink2);
			Label(Out, LayerId + 2, Geometry, I.Value.ToString(), Cx - ColW * 0.45f, Bottom + 4.f, 15.f, true, (I.bInZone ? Ink() : InkLabel()).CopyWithNewOpacity(A));
			Label(Out, LayerId + 2, Geometry, I.Unit.ToString(), Cx - ColW * 0.45f, Bottom + 20.f, 9.f, false, InkDim().CopyWithNewOpacity(A));
		}

		if (S.bAllInZone)
		{
			const int32 Secs = FMath::FloorToInt(S.InZoneSeconds);
			const FVector2f Corners[] = { { 1.f, 1.f }, { Size.X - 1.f, 1.f }, { Size.X - 1.f, Size.Y - 1.f }, { 1.f, Size.Y - 1.f }, { 1.f, 1.f } };
			Line(Out, LayerId + 3, Geometry, TArray<FVector2f>(Corners, UE_ARRAY_COUNT(Corners)), Confirmed().CopyWithNewOpacity(A), 3.f);
			Label(Out, LayerId + 3, Geometry, FString::Printf(TEXT("Weaning zone %d:%02d"), Secs / 60, Secs % 60), Size.X - 150.f, Size.Y - 16.f, 11.f, true, Confirmed().CopyWithNewOpacity(A));
		}
		return LayerId + 3;
	}

protected:
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(280.0, 200.0); }

private:
	TWeakObjectPtr<UVentStatusPanel> Owner;
};

TSharedRef<SWidget> UVentStatusPanel::RebuildWidget()
{
	MyPanel = SNew(SVentStatusPanel, this);
	return MyPanel.ToSharedRef();
}

void UVentStatusPanel::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyPanel.Reset();
}

#undef LOCTEXT_NAMESPACE
