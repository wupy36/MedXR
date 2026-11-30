#include "Widgets/Components/MedXRWaveform.h"

#include "CommonBorder.h"
#include "Components/SizeBox.h"
#include "MedXRComponentBuild.h"
#include "Rendering/DrawElements.h"
#include "Slate/SMedXRVectorArt.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "Style/MedXRVectorArt.h"
#include "ViewModels/MedXRViewModel.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

using namespace MedXRBuild;

// ---------------------------------------------------------------------------------------------------------------
/** Grid (3 lines, surface-200, 1 px), dashed baseline (ink-muted, 4 on / 6 off), 3 px trace. */
class SMedXRWaveGraph : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMedXRWaveGraph) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, TWeakObjectPtr<UMedXRWaveform> InOwner)
	{
		Owner = InOwner;
		ForceVolatile(true); // live data: repaint every frame while visible
	}

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool) const override
	{
		const UMedXRWaveform* Wave = Owner.Get();
		if (!Wave)
		{
			return LayerId;
		}
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		if (!(Size.X >= 1.f && Size.Y >= 1.f)) // zero-size lines make empty render batches (RHI assert)
		{
			return LayerId;
		}
		const FLinearColor Alpha(1.f, 1.f, 1.f, InWidgetStyle.GetColorAndOpacityTint().A);

		// Grid at 1/4, 2/4, 3/4 of the height.
		const FLinearColor GridColor = MedXRStyle::Color(EMedXRColor::Surface200) * Alpha;
		for (int32 G = 1; G < 4; ++G)
		{
			const float Y = Size.Y * G / 4.f;
			FSlateDrawElement::MakeLines(Out, LayerId, Geometry.ToPaintGeometry(), TArray<FVector2f>{ FVector2f(0.f, Y), FVector2f(Size.X, Y) },
				ESlateDrawEffect::None, GridColor, false, 1.f);
		}

		Data.Points.Reset();
		const IMedXRWaveformSource* Source = Wave->ResolveSource();
		bool bHasData = Source && Source->GetWaveformData(Wave->GetChannel(), Data);
		if (!bHasData && !Source && WantsDemo())
		{
			UMedXRWaveform::MakeDemoData(Wave->GetChannel(), Data);
			bHasData = true;
		}
		if (!bHasData)
		{
			return LayerId;
		}

		const float Range = FMath::Max(Data.MaxValue - Data.MinValue, KINDA_SMALL_NUMBER);
		constexpr float Inset = 4.f; // keep the 3 px trace inside the graph, as the design's (ht - 8) mapping
		auto MapY = [&](float V) { return Size.Y - Inset - (FMath::Clamp(V, Data.MinValue, Data.MaxValue) - Data.MinValue) / Range * (Size.Y - 2.f * Inset); };

		// Dashed baseline.
		const float BaseY = MapY(Data.Baseline);
		TArray<TArray<FVector2f>> Dashes;
		SMedXRVectorArt::DashPolyline({ FVector2f(0.f, BaseY), FVector2f(Size.X, BaseY) }, 4.f, 6.f, Dashes);
		const FLinearColor BaseColor = MedXRStyle::Color(EMedXRColor::InkMuted) * Alpha;
		for (TArray<FVector2f>& Dash : Dashes)
		{
			if (!SMedXRVectorArt::IsDrawablePolyline(Dash))
			{
				continue;
			}
			FSlateDrawElement::MakeLines(Out, LayerId, Geometry.ToPaintGeometry(), MoveTemp(Dash), ESlateDrawEffect::None, BaseColor, true, 1.f);
		}

		// Trace.
		if (Data.Points.Num() >= 2)
		{
			TArray<FVector2f> Trace;
			Trace.Reserve(Data.Points.Num());
			for (const FVector2f& P : Data.Points)
			{
				Trace.Add(FVector2f(FMath::Clamp(P.X, 0.f, 1.f) * Size.X, MapY(P.Y)));
			}
			const FLinearColor TraceColor = MedXRStyle::Color(Wave->GetChannel() == EMedXRWaveChannel::Flow ? EMedXRColor::SignalCyan : EMedXRColor::Bone) * Alpha;
			if (SMedXRVectorArt::IsDrawablePolyline(Trace))
			FSlateDrawElement::MakeLines(Out, LayerId + 1, Geometry.ToPaintGeometry(), MoveTemp(Trace), ESlateDrawEffect::None, TraceColor, true, 3.f);
		}
		return LayerId + 1;
	}

protected:
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.0, 120.0); }

private:
	bool WantsDemo() const;

	TWeakObjectPtr<UMedXRWaveform> Owner;
	mutable FMedXRWaveformData Data; // reused between paints
};

// ---------------------------------------------------------------------------------------------------------------
TSharedRef<SWidget> UMedXRWaveGraph::RebuildWidget()
{
	MyGraph = SNew(SMedXRWaveGraph, Owner);
	return MyGraph.ToSharedRef();
}

void UMedXRWaveGraph::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyGraph.Reset();
}

// ---------------------------------------------------------------------------------------------------------------
void UMedXRWaveform::MakeDemoData(EMedXRWaveChannel InChannel, FMedXRWaveformData& Out)
{
	const bool bFlow = InChannel == EMedXRWaveChannel::Flow;
	constexpr int32 N = 240;
	constexpr float Breaths = 3.f;
	Out.Points.Reset(N + 1);
	for (int32 K = 0; K <= N; ++K)
	{
		const float T = static_cast<float>(K) / N * Breaths;
		Out.Points.Add(FVector2f(static_cast<float>(K) / N, MedXRVectorArt::SampleBreath(bFlow, T - FMath::FloorToFloat(T), 0.33f)));
	}
	Out.MinValue = bFlow ? -1.f : 0.f;
	Out.MaxValue = 1.f;
	Out.Baseline = bFlow ? 0.f : 0.2f;
}

const IMedXRWaveformSource* UMedXRWaveform::ResolveSource() const
{
	if (const IMedXRWaveformSource* Explicit = Cast<IMedXRWaveformSource>(Source))
	{
		return Explicit;
	}
	return Cast<IMedXRWaveformSource>(GetViewModel());
}

bool SMedXRWaveGraph::WantsDemo() const
{
	// Demo data only when nothing could ever supply data (no source and no viewmodel).
	return Owner.IsValid() && Owner->ShowsDemoWhenEmpty() && Owner->GetViewModel() == nullptr;
}

void UMedXRWaveform::SetSource(UObject* InSource)
{
	Source = (InSource && InSource->Implements<UMedXRWaveformSource>()) ? InSource : nullptr;
}

void UMedXRWaveform::SetChannel(EMedXRWaveChannel InChannel)
{
	Channel = InChannel;
	ApplyHead();
}

void UMedXRWaveform::SetGraphSize(FVector2D InSize)
{
	GraphSize = InSize;
	if (GraphBox)
	{
		GraphBox->SetWidthOverride(GraphSize.X);
		GraphBox->SetHeightOverride(GraphSize.Y);
	}
}

void UMedXRWaveform::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens;

	UCommonBorder* Well = Make<UCommonBorder>(Tree, TEXT("Well"));
	Well->SetStyle(UMedXRBorderStyle_Well::StaticClass());
	Well->SetPadding(FMargin(Space::Space4));
	Well->SetVisibility(ESlateVisibility::HitTestInvisible);
	Tree.RootWidget = Well;

	UVerticalBox* Column = Make<UVerticalBox>(Tree, TEXT("Column"));
	Well->AddChild(Column);

	UHorizontalBox* Head = Make<UHorizontalBox>(Tree, TEXT("Head"));
	AddV(Column, Head);
	LabelText = Text(Tree, TEXT("Label"), EMedXRTypeStyle::CaptionStrong);
	AddH(Head, LabelText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UnitText = Text(Tree, TEXT("Unit"), EMedXRTypeStyle::Caption);
	AddH(Head, UnitText);

	GraphBox = Make<USizeBox>(Tree, TEXT("GraphBox"));
	AddV(Column, GraphBox, Space::Space2);
	Graph = Make<UMedXRWaveGraph>(Tree, TEXT("Graph"));
	Graph->Owner = this;
	GraphBox->AddChild(Graph);
	SetGraphSize(GraphSize);
	ApplyHead();
}

void UMedXRWaveform::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	SetGraphSize(GraphSize);
	ApplyHead();
}

void UMedXRWaveform::ApplyHead()
{
	if (!LabelText)
	{
		return;
	}
	const bool bFlow = Channel == EMedXRWaveChannel::Flow;
	const bool bVolume = Channel == EMedXRWaveChannel::Volume;
	const FText DefaultLabel = bFlow ? LOCTEXT("WaveFlow", "Flow") : (bVolume ? LOCTEXT("WaveVolume", "Volume") : LOCTEXT("WavePaw", "Paw"));
	const FText DefaultUnit = bFlow ? LOCTEXT("WaveFlowUnit", "L/min") : (bVolume ? LOCTEXT("WaveVolumeUnit", "mL") : LOCTEXT("WavePawUnit", "cmH2O"));
	LabelText->SetText(!LabelOverride.IsEmpty() ? LabelOverride : DefaultLabel);
	LabelText->SetColorToken(bFlow ? EMedXRColor::SignalCyan : EMedXRColor::Bone);
	UnitText->SetText(!UnitOverride.IsEmpty() ? UnitOverride : DefaultUnit);
}

void UMedXRWaveform::NativeRefresh()
{
	// The graph reads the source every frame; only the head depends on fields.
	ApplyHead();
}

#undef LOCTEXT_NAMESPACE
