#include "UI/SVentScreen.h"

#include "Fonts/SlateFontInfo.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "VentilatorController.h"

namespace VentScreen
{
	// Trace ranges (display scaling only).
	constexpr float PawMax = 40.f;
	constexpr float FlowMax = 1.0f;
	constexpr float VolMax = 800.f;

	const FLinearColor Bg(0.02f, 0.025f, 0.03f);
	const FLinearColor Grid(0.12f, 0.14f, 0.16f);
	const FLinearColor Text(0.85f, 0.88f, 0.9f);
	const FLinearColor Dim(0.5f, 0.55f, 0.6f);
	const FLinearColor PawC(1.0f, 0.82f, 0.2f);
	const FLinearColor FlowC(0.3f, 0.95f, 0.45f);
	const FLinearColor VolC(0.3f, 0.75f, 1.0f);
	const FLinearColor AlarmC(0.95f, 0.15f, 0.12f);

	FString AlarmText(EVentAlarm A)
	{
		if (EnumHasAnyFlags(A, EVentAlarm::Disconnect))     return TEXT("! DISCONNECT - CHECK CIRCUIT");
		if (EnumHasAnyFlags(A, EVentAlarm::HighPressure))   return TEXT("! HIGH PRESSURE");
		if (EnumHasAnyFlags(A, EVentAlarm::LowPressure))    return TEXT("! LOW PRESSURE");
		if (EnumHasAnyFlags(A, EVentAlarm::LowTidalVolume)) return TEXT("! LOW TIDAL VOLUME");
		return FString();
	}

	const TCHAR* StateText(EVentState S)
	{
		switch (S)
		{
		case EVentState::Off:         return TEXT("OFF");
		case EVentState::Standby:     return TEXT("STANDBY");
		case EVentState::Ventilating: return TEXT("VENTILATING");
		case EVentState::Alarm:       return TEXT("ALARM");
		}
		return TEXT("");
	}
}

void SVentScreen::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	DrawSize = InArgs._DrawSize;
	SetCanTick(false);
	ForceVolatile(true); // repaint whenever the widget component redraws
}

int32 SVentScreen::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace VentScreen;

	const FVector2f Size = FVector2f(G.GetLocalSize());
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Big = FCoreStyle::GetDefaultFontStyle("Bold", 34);
	const FSlateFontInfo Mid = FCoreStyle::GetDefaultFontStyle("Regular", 22);
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Regular", 16);

	auto Box = [&](const FVector2f& Pos, const FVector2f& BoxSize, const FLinearColor& C, int32 Layer)
	{
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, C);
	};
	auto Label = [&](const FVector2f& Pos, const FString& S, const FSlateFontInfo& Font, const FLinearColor& C, int32 Layer)
	{
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(FVector2f(Size.X, 60.f), FSlateLayoutTransform(Pos)), S, Font, ESlateDrawEffect::None, C);
	};

	Box(FVector2f::ZeroVector, Size, Bg, LayerId);

	const UVentilatorController* Vent = Controller.Get();
	if (!Vent)
	{
		return LayerId;
	}

	// Layout: traces on the left 72%, numerics on the right.
	const float BannerH = 56.f;
	const float TraceW = Size.X * 0.72f;
	const float TraceTop = BannerH + 8.f;
	const float LaneH = (Size.Y - TraceTop - 8.f) / 3.f;

	// Alarm banner (colour + icon + text).
	const EVentAlarm Alarms = Vent->GetActiveAlarms();
	if (Alarms != EVentAlarm::None)
	{
		Box(FVector2f(0, 0), FVector2f(Size.X, BannerH), AlarmC, LayerId + 1);
		Label(FVector2f(16, 6), AlarmText(Alarms), Big, FLinearColor::White, LayerId + 2);
	}
	else
	{
		Label(FVector2f(16, 10), FString::Printf(TEXT("%s   %s"), Vent->IsPressureControl() ? TEXT("PC") : TEXT("VC"), StateText(Vent->GetState())), Mid, Text, LayerId + 2);
	}

	// Lane baselines and labels.
	const TCHAR* LaneNames[3] = { TEXT("Paw cmH2O"), TEXT("Flow L/s"), TEXT("Vol mL") };
	const FLinearColor LaneColors[3] = { PawC, FlowC, VolC };
	for (int32 i = 0; i < 3; ++i)
	{
		const float Top = TraceTop + i * LaneH;
		Box(FVector2f(0, Top + LaneH - 1.f), FVector2f(TraceW, 1.f), Grid, LayerId + 1);
		Label(FVector2f(8, Top + 2.f), LaneNames[i], Small, LaneColors[i], LayerId + 2);
	}
	// Zero-flow line sits mid-lane.
	Box(FVector2f(0, TraceTop + LaneH * 1.5f), FVector2f(TraceW, 1.f), Grid, LayerId + 1);

	// Traces: oldest at left, newest at right, across the full buffer window.
	const float Window = FMath::Max(Vent->GetBufferSeconds(), 0.1f);
	const float TNow = Vent->GetLatestSample().T;
	PawPts.Reset();
	FlowPts.Reset();
	VolPts.Reset();

	Vent->ForEachSample([&](const FVentSample& S)
	{
		const float X = TraceW * FMath::Clamp(1.f - (TNow - S.T) / Window, 0.f, 1.f);
		const float PawN  = FMath::Clamp(S.Paw_cmH2O / PawMax, 0.f, 1.f);
		const float FlowN = FMath::Clamp(S.Flow_L_s / FlowMax, -1.f, 1.f);
		const float VolN  = FMath::Clamp(S.Volume_mL / VolMax, 0.f, 1.f);
		PawPts.Emplace(X, TraceTop + LaneH * (1.f - PawN) - 1.f);
		FlowPts.Emplace(X, TraceTop + LaneH * 1.5f - FlowN * LaneH * 0.48f);
		VolPts.Emplace(X, TraceTop + LaneH * 2.f + LaneH * (1.f - VolN) - 1.f);
	});

	const FPaintGeometry Full = G.ToPaintGeometry();
	if (PawPts.Num() > 1)
	{
		FSlateDrawElement::MakeLines(Out, LayerId + 3, Full, PawPts, ESlateDrawEffect::None, PawC, true, 3.f);
		FSlateDrawElement::MakeLines(Out, LayerId + 3, Full, FlowPts, ESlateDrawEffect::None, FlowC, true, 3.f);
		FSlateDrawElement::MakeLines(Out, LayerId + 3, Full, VolPts, ESlateDrawEffect::None, VolC, true, 3.f);
	}

	// Numerics.
	const FVentSettings& Set = Vent->GetSettings();
	const float NX = TraceW + 20.f;
	float NY = TraceTop;
	auto Numeric = [&](const TCHAR* Name, const FString& Value, const FLinearColor& C)
	{
		Label(FVector2f(NX, NY), Name, Small, Dim, LayerId + 2);
		Label(FVector2f(NX, NY + 18.f), Value, Big, C, LayerId + 2);
		NY += 76.f;
	};
	Numeric(TEXT("Ppeak"), FString::Printf(TEXT("%.0f"), Vent->GetLastPeakPressure()), PawC);
	Numeric(TEXT("PEEP set"), FString::Printf(TEXT("%.0f"), Set.PEEP_cmH2O), PawC);
	Numeric(TEXT("Vte"), FString::Printf(TEXT("%.0f"), Vent->GetLastExhaledVt()), VolC);
	Numeric(Vent->IsPressureControl() ? TEXT("Pinsp set") : TEXT("Vt set"),
		Vent->IsPressureControl() ? FString::Printf(TEXT("%.0f"), Set.InspPressure_cmH2O) : FString::Printf(TEXT("%.0f"), Set.TidalVolume_mL), Text);
	Numeric(TEXT("RR set"), FString::Printf(TEXT("%.0f"), Set.RespRate_bpm), Text);
	Label(FVector2f(NX, NY), Vent->IsCircuitConnected() ? TEXT("Circuit: connected") : TEXT("! Circuit: OPEN"), Small,
		Vent->IsCircuitConnected() ? Dim : AlarmC, LayerId + 2);

	return LayerId + 4;
}
