#include "UI/VentScreen.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Spacer.h"
#include "Components/WidgetSwitcher.h"
#include "UI/VentG5Style.h"
#include "UI/VentG5Widgets.h"
#include "UI/VentScreenViewModel.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "Widgets/Components/MedXRStepCard.h"

#define LOCTEXT_NAMESPACE "VentScreen"

using namespace VentG5;

namespace VentScreenLayout
{
	constexpr float Pad = 6.f;
	constexpr float TopH = 56.f;
	constexpr float BodyH = 560.f;
	constexpr float BottomH = 40.f;
	constexpr float LeftW = 240.f;
	constexpr float RightW = 140.f;
	constexpr float WaveH = 150.f;
	constexpr float LungPanelW = 300.f;
	constexpr float MainRowH = 70.f;
	constexpr float SecondaryRowH = 44.f;
	constexpr float AdjustW = 250.f;
	static_assert(Pad + TopH + Pad + BodyH + Pad + BottomH + Pad == UVentScreen::HeightPx, "rows fill the screen height");

	// Ids for the adjust panel's buttons besides the keypad keys (VentKey).
	constexpr int32 KeyMinus = 100;
	constexpr int32 KeyPlus = 101;
	constexpr int32 KeyClose = 102;

	// Ids for the Graphics window's choices.
	constexpr int32 GfxLowerLeft = 0;   // + EVentLowerLeft
	constexpr int32 GfxLowerRight = 10; // + EVentLowerRight

	// Ids for the Tools / Additions buttons and the Patient window's choices.
	constexpr int32 ToolO2 = 0;
	constexpr int32 ToolManual = 1;
	constexpr int32 ToolSigh = 2;
	constexpr int32 PatMale = 0;
	constexpr int32 PatFemale = 1;
	constexpr int32 PatEffort = 10; // + level
}

namespace
{
	UButton* MakeTextButton(UWidgetTree& Tree, const FString& Name, const FText& Label, const FLinearColor& Edge)
	{
		UButton* Btn = Tree.ConstructWidget<UButton>(UButton::StaticClass(), *Name);
		Btn->SetStyle(ButtonStyle(Pill(), Edge, 6.f));
		UTextBlock* T = Text(Tree, *(Name + TEXT("Text")), 17.f, true, Ink(), ETextJustify::Center, Label);
		if (UButtonSlot* S = Cast<UButtonSlot>(Btn->AddChild(T)))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetVerticalAlignment(VAlign_Center);
		}
		return Btn;
	}

	UBorder* Well(UWidgetTree& Tree, const FString& Name, const FMargin& Padding)
	{
		return Box(Tree, *Name, WellBg(), 6.f, Padding, WellEdge(), 1.f);
	}

	UTextBlock* Para(UWidgetTree& Tree, const FString& Name, float Px, const FLinearColor& Color = Ink(), const FText& InText = FText::GetEmpty())
	{
		UTextBlock* T = Text(Tree, *Name, Px, false, Color, ETextJustify::Left, InText);
		T->SetAutoWrapText(true);
		return T;
	}

	UHorizontalBox* Row(UWidgetTree& Tree, const FString& Name)
	{
		return Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *Name);
	}

	UVerticalBox* Column(UWidgetTree& Tree, const FString& Name)
	{
		return Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *Name);
	}

	FText WindowName(EVentWindow W)
	{
		switch (W)
		{
		case EVentWindow::Patient:    return LOCTEXT("WinPatient", "Patient");
		case EVentWindow::Additions:  return LOCTEXT("WinAdditions", "Additions");
		case EVentWindow::Modes:      return LOCTEXT("WinModes", "Modes");
		case EVentWindow::Controls:   return LOCTEXT("WinControls", "Controls");
		case EVentWindow::Alarms:     return LOCTEXT("WinAlarms", "Alarms: limits");
		case EVentWindow::Monitoring: return LOCTEXT("WinMonitoring", "Monitoring");
		case EVentWindow::Graphics:   return LOCTEXT("WinGraphics", "Graphics");
		case EVentWindow::Tools:      return LOCTEXT("WinTools", "Tools");
		case EVentWindow::Events:     return LOCTEXT("WinEvents", "Events");
		case EVentWindow::System:     return LOCTEXT("WinSystem", "System");
		default:                      return FText::GetEmpty();
		}
	}
}

UVentG5Button* UVentScreen::MakeButton(UWidgetTree& Tree, const FString& Name, int32 Id, const FText& Label, float W, float H, float FontPx,
	void (UVentScreen::*Handler)(int32))
{
	UVentG5Button* B = Tree.ConstructWidget<UVentG5Button>(UVentG5Button::StaticClass(), *Name);
	B->Setup(Id, Label, W, H, FontPx);
	B->OnPressed.AddUObject(this, Handler);
	return B;
}

UVentG5Control* UVentScreen::MakeControl(UWidgetTree& Tree, const FString& Name, bool bRound, float W, float H)
{
	UVentG5Control* C = Tree.ConstructWidget<UVentG5Control>(UVentG5Control::StaticClass(), *Name);
	C->SetShape(bRound, W, H);
	C->OnPressed.AddUObject(this, &UVentScreen::HandleItemPressed);
	return C;
}

void UVentScreen::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace VentScreenLayout;

	PreviewViewModel = NewObject<UVentScreenViewModel>(this, TEXT("PreviewViewModel"), RF_Transient);

	UBorder* Screen = Box(Tree, TEXT("Screen"), ScreenBg(), 0.f, FMargin(Pad));
	Tree.RootWidget = Sized(Tree, TEXT("ScreenSize"), WidthPx, HeightPx, Screen);
	UVerticalBox* Rows = Column(Tree, TEXT("Rows"));
	Screen->SetContent(Rows);
	WindowTabs.Reset();
	auto Tab = [&](EVentWindow W, const FText& Label, float Width, float Height, float Font)
	{
		UVentG5Button* B = MakeButton(Tree, FString::Printf(TEXT("Tab%d"), static_cast<int32>(W)), static_cast<int32>(W), Label, Width, Height, Font, &UVentScreen::HandleWindowButton);
		WindowTabs.Add(B);
		return B;
	};

	// ---- Top: alarm bar, tabs, mode box.
	UHorizontalBox* Top = Row(Tree, TEXT("Top"));
	AddV(Rows, Sized(Tree, TEXT("TopSize"), -1.f, TopH, Top), 0.f);
	AlarmBar = Tree.ConstructWidget<UVentG5AlarmBar>(UVentG5AlarmBar::StaticClass(), TEXT("AlarmBar"));
	AddH(Top, AlarmBar, 0.f, true);
	AddH(Top, Tab(EVentWindow::Patient, LOCTEXT("Patient", "Patient"), 86.f, 40.f, 14.f), 8.f, false, VAlign_Bottom);
	AddH(Top, Tab(EVentWindow::Additions, LOCTEXT("Additions", "Additions"), 96.f, 40.f, 14.f), 4.f, false, VAlign_Bottom);
	AddH(Top, Tab(EVentWindow::Modes, LOCTEXT("Modes", "Modes"), 80.f, 40.f, 14.f), 4.f, false, VAlign_Bottom);
	UBorder* ModeBox = Box(Tree, TEXT("ModeBox"), PillActive(), 6.f, FMargin(8.f, 2.f), PillEdge(), 1.5f);
	ModeBox->SetVerticalAlignment(VAlign_Center);
	AddH(Top, Sized(Tree, TEXT("ModeSize"), RightW, TopH, ModeBox), 8.f);
	UVerticalBox* ModeColumn = Column(Tree, TEXT("ModeColumn"));
	ModeBox->SetContent(ModeColumn);
	ModeText = Text(Tree, TEXT("Mode"), 26.f, true, Ink(), ETextJustify::Right);
	AddV(ModeColumn, ModeText, 0.f, false, HAlign_Right);
	PatientText = Text(Tree, TEXT("PatientGroup"), 12.f, false, InkLabel(), ETextJustify::Right);
	AddV(ModeColumn, PatientText, -4.f, false, HAlign_Right);

	// ---- Body: the main area (with windows and the adjust panel over it) and the controls on the right.
	UHorizontalBox* Body = Row(Tree, TEXT("Body"));
	AddV(Rows, Sized(Tree, TEXT("BodySize"), -1.f, BodyH, Body), Pad);
	UOverlay* Main = Tree.ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Main"));
	AddH(Body, Main, 0.f, true);
	UHorizontalBox* Monitor = Row(Tree, TEXT("MonitorArea"));
	if (UOverlaySlot* S = Main->AddChildToOverlay(Monitor))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}

	// Left: main monitoring parameters over the secondary list.
	UBorder* Left = Well(Tree, TEXT("Monitoring"), FMargin(2.f, 6.f));
	AddH(Monitor, Sized(Tree, TEXT("MonitoringSize"), LeftW, -1.f, Left), 0.f);
	UVerticalBox* LeftColumn = Column(Tree, TEXT("MonitoringColumn"));
	Left->SetContent(LeftColumn);
	MainReadouts.Reset();
	for (int32 K = 0; K < 5; ++K)
	{
		UVentG5Readout* R = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), *FString::Printf(TEXT("Main%d"), K));
		R->SetLarge(true);
		AddV(LeftColumn, Sized(Tree, *FString::Printf(TEXT("MainSize%d"), K), -1.f, MainRowH, R), 0.f);
		MainReadouts.Add(R);
	}
	UBorder* Divider = Box(Tree, TEXT("Divider"), WellEdge(), 0.f, FMargin(0.f));
	AddV(LeftColumn, Sized(Tree, TEXT("DividerSize"), -1.f, 1.f, Divider), 4.f);
	SecondaryReadouts.Reset();
	for (int32 K = 0; K < 4; ++K)
	{
		UVentG5Readout* R = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), *FString::Printf(TEXT("Secondary%d"), K));
		R->SetLarge(false);
		AddV(LeftColumn, Sized(Tree, *FString::Printf(TEXT("SecondarySize%d"), K), -1.f, SecondaryRowH, R), K == 0 ? 4.f : 0.f);
		SecondaryReadouts.Add(R);
	}

	// Centre: Paw and Flow, then the Dynamic Lung (or Vent Status) beside Volume (or a loop).
	UVerticalBox* Centre = Column(Tree, TEXT("Centre"));
	AddH(Monitor, Centre, Pad, true);
	Graphs.Reset();
	auto MakeGraph = [&](const FString& Name, EMedXRWaveChannel Channel)
	{
		UVentG5Graph* G = Tree.ConstructWidget<UVentG5Graph>(UVentG5Graph::StaticClass(), *Name);
		G->SetChannel(Channel);
		Graphs.Add(G);
		UBorder* W = Well(Tree, Name + TEXT("Well"), FMargin(2.f));
		W->SetContent(G);
		return W;
	};
	AddV(Centre, Sized(Tree, TEXT("PawSize"), -1.f, WaveH, MakeGraph(TEXT("PawGraph"), EMedXRWaveChannel::Pressure)), 0.f);
	AddV(Centre, Sized(Tree, TEXT("FlowSize"), -1.f, WaveH, MakeGraph(TEXT("FlowGraph"), EMedXRWaveChannel::Flow)), Pad);
	UHorizontalBox* Lower = Row(Tree, TEXT("Lower"));
	AddV(Centre, Lower, Pad, true);

	LowerLeftSwitcher = Tree.ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("LowerLeft"));
	AddH(Lower, Sized(Tree, TEXT("LungSize"), LungPanelW, -1.f, LowerLeftSwitcher), 0.f);
	UBorder* LungWell = Well(Tree, TEXT("LungWell"), FMargin(8.f, 4.f, 8.f, 4.f));
	LowerLeftSwitcher->AddChild(LungWell);
	UVerticalBox* LungColumn = Column(Tree, TEXT("LungColumn"));
	LungWell->SetContent(LungColumn);
	AddV(LungColumn, Text(Tree, TEXT("LungTitle"), 14.f, true, InkLabel(), ETextJustify::Left, LOCTEXT("DynamicLung", "Dynamic Lung")), 0.f);
	Lung = Tree.ConstructWidget<UVentDynamicLung>(UVentDynamicLung::StaticClass(), TEXT("Lung"));
	AddV(LungColumn, Lung, 0.f, true);
	UHorizontalBox* LungValues = Row(Tree, TEXT("LungValues"));
	AddV(LungColumn, LungValues, 0.f);
	ComplianceReadout = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), TEXT("Cstat"));
	ComplianceReadout->SetLarge(false);
	AddH(LungValues, ComplianceReadout, 0.f, true);
	ResistanceReadout = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), TEXT("Rinsp"));
	ResistanceReadout->SetLarge(false);
	AddH(LungValues, ResistanceReadout, 0.f, true);

	UBorder* StatusWell = Well(Tree, TEXT("StatusWell"), FMargin(6.f, 4.f));
	LowerLeftSwitcher->AddChild(StatusWell);
	UVerticalBox* StatusColumn = Column(Tree, TEXT("StatusColumn"));
	StatusWell->SetContent(StatusColumn);
	AddV(StatusColumn, Text(Tree, TEXT("StatusTitle"), 14.f, true, InkLabel(), ETextJustify::Left, LOCTEXT("VentStatus", "Vent Status")), 0.f);
	VentStatus = Tree.ConstructWidget<UVentStatusPanel>(UVentStatusPanel::StaticClass(), TEXT("VentStatusPanel"));
	AddV(StatusColumn, VentStatus, 2.f, true);

	UBorder* LowerWell = MakeGraph(TEXT("VolumeGraph"), EMedXRWaveChannel::Volume);
	LowerGraph = Graphs.Last();
	AddH(Lower, LowerWell, Pad, true);

	// Over the main area: the open window (left) and the adjust panel (right, beside the controls).
	UHorizontalBox* Layer = Row(Tree, TEXT("WindowLayer"));
	Layer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UOverlaySlot* S = Main->AddChildToOverlay(Layer))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
	WindowPanel = Box(Tree, TEXT("Window"), Shade(ScreenBg(), 0.85f), 8.f, FMargin(10.f, 6.f, 10.f, 10.f), PillEdge(), 2.f);
	AddH(Layer, WindowPanel, 0.f, true);
	BuildWindows(Tree);
	BuildAdjustPanel(Tree);
	AddH(Layer, Sized(Tree, TEXT("AdjustSize"), AdjustW, -1.f, AdjustPanel), Pad);

	// Right: control buttons, Controls / Alarms, Cancel / Confirm.
	UVerticalBox* Right = Column(Tree, TEXT("Right"));
	AddH(Body, Sized(Tree, TEXT("RightSize"), RightW, -1.f, Right), Pad);
	Controls.Reset();
	for (int32 K = 0; K < 4; ++K)
	{
		UVentG5Control* C = MakeControl(Tree, FString::Printf(TEXT("Control%d"), K), true, UVentG5Control::DiameterPx, UVentG5Control::DiameterPx);
		AddV(Right, C, K == 0 ? 0.f : 8.f, false, HAlign_Center);
		Controls.Add(C);
	}
	AddV(Right, Tab(EVentWindow::Controls, LOCTEXT("Controls", "Controls"), RightW, 38.f, 14.f), 10.f);
	AddV(Right, Tab(EVentWindow::Alarms, LOCTEXT("Alarms", "Alarms"), RightW, 38.f, 14.f), 6.f);
	CancelButton = MakeTextButton(Tree, TEXT("Cancel"), LOCTEXT("Cancel", "Cancel"), PillEdge());
	AddV(Right, Sized(Tree, TEXT("CancelSize"), RightW, 44.f, CancelButton), 10.f);
	ConfirmButton = MakeTextButton(Tree, TEXT("Confirm"), LOCTEXT("Confirm", "Confirm"), Pending());
	AddV(Right, Sized(Tree, TEXT("ConfirmSize"), RightW, 44.f, ConfirmButton), 6.f);
	CancelButton->OnClicked.AddDynamic(this, &UVentScreen::HandleCancel);
	ConfirmButton->OnClicked.AddDynamic(this, &UVentScreen::HandleConfirm);

	// ---- Bottom: window tabs and status.
	UHorizontalBox* Bottom = Row(Tree, TEXT("Bottom"));
	AddV(Rows, Sized(Tree, TEXT("BottomSize"), -1.f, BottomH, Bottom), Pad);
	const TPair<EVentWindow, FText> BottomTabs[] = {
		{ EVentWindow::Monitoring, LOCTEXT("Monitoring", "Monitoring") }, { EVentWindow::Graphics, LOCTEXT("Graphics", "Graphics") },
		{ EVentWindow::Tools, LOCTEXT("Tools", "Tools") }, { EVentWindow::Events, LOCTEXT("Events", "Events") }, { EVentWindow::System, LOCTEXT("System", "System") } };
	for (int32 K = 0; K < UE_ARRAY_COUNT(BottomTabs); ++K)
	{
		AddH(Bottom, Tab(BottomTabs[K].Key, BottomTabs[K].Value, 124.f, BottomH, 14.f), K == 0 ? 0.f : 6.f);
	}
	AddH(Bottom, Tree.ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("BottomSpacer")), 0.f, true);
	StatusText = Text(Tree, TEXT("Status"), 16.f, true, InkLabel(), ETextJustify::Right);
	AddH(Bottom, StatusText, 8.f, false, VAlign_Center);

	// The editor-world panel is never given a viewmodel or constructed, so fill it with the preview now.
	Refresh();
}

void UVentScreen::BuildWindows(UWidgetTree& Tree)
{
	using namespace VentScreenLayout;
	UVerticalBox* WinColumn = Column(Tree, TEXT("WindowColumn"));
	WindowPanel->SetContent(WinColumn);
	UHorizontalBox* TitleRow = Row(Tree, TEXT("WindowTitleRow"));
	AddV(WinColumn, TitleRow, 0.f);
	WindowTitle = Text(Tree, TEXT("WindowTitle"), 20.f, true, Ink());
	AddH(TitleRow, WindowTitle, 0.f, true, VAlign_Center);
	AddH(TitleRow, MakeButton(Tree, TEXT("WindowClose"), static_cast<int32>(EVentWindow::None), LOCTEXT("Close", "X"), 44.f, 36.f, 18.f,
		&UVentScreen::HandleWindowButton), 8.f);

	WindowSwitcher = Tree.ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("WindowPages"));
	AddV(WinColumn, WindowSwitcher, 8.f, true);
	auto Page = [&](const FString& Name)
	{
		UVerticalBox* P = Column(Tree, Name);
		WindowSwitcher->AddChild(P);
		return P;
	};
	auto Caption = [&](const FString& Name, const FText& Label)
	{
		return Text(Tree, *Name, 14.f, true, InkLabel(), ETextJustify::Left, Label);
	};

	ItemControls.SetNum(VentItem::Count);

	// Pages in EVentWindow order (index = window - 1).
	// Patient.
	{
		UVerticalBox* P = Page(TEXT("PagePatient"));
		UHorizontalBox* Gender = Row(Tree, TEXT("PatGenderRow"));
		AddV(P, Gender, 0.f);
		AddH(Gender, Sized(Tree, TEXT("PatGenderCap"), 150.f, -1.f, Caption(TEXT("PatGenderLabel"), LOCTEXT("Gender", "Gender"))), 0.f, false, VAlign_Center);
		PatientButtons.Reset();
		PatientButtons.Add(MakeButton(Tree, TEXT("PatMale"), PatMale, LOCTEXT("Male", "Male"), 110.f, 44.f, 15.f, &UVentScreen::HandlePatientButton));
		PatientButtons.Add(MakeButton(Tree, TEXT("PatFemale"), PatFemale, LOCTEXT("Female", "Female"), 110.f, 44.f, 15.f, &UVentScreen::HandlePatientButton));
		AddH(Gender, PatientButtons[0], 0.f);
		AddH(Gender, PatientButtons[1], 8.f);

		UHorizontalBox* Height = Row(Tree, TEXT("PatHeightRow"));
		AddV(P, Height, 10.f);
		AddH(Height, Sized(Tree, TEXT("PatHeightCap"), 150.f, -1.f, Caption(TEXT("PatHeightLabel"), LOCTEXT("HeightCap", "Height"))), 0.f, false, VAlign_Center);
		ItemControls[VentItem::Height] = MakeControl(Tree, TEXT("PatHeight"), false, 130.f, 64.f);
		AddH(Height, ItemControls[VentItem::Height], 0.f);
		PatientInfoText = Para(Tree, TEXT("PatInfo"), 14.f);
		AddH(Height, PatientInfoText, 14.f, true, VAlign_Center);

		AddV(P, Caption(TEXT("PatEffortCap"), LOCTEXT("EffortCap", "Simulated patient breathing (instructor)")), 18.f);
		UHorizontalBox* Effort = Row(Tree, TEXT("PatEffortRow"));
		AddV(P, Effort, 6.f);
		const FText Levels[UVentScreenViewModel::EffortLevels] = { LOCTEXT("EffNone", "None (sedated)"), LOCTEXT("EffWeak", "Weak"),
			LOCTEXT("EffNormal", "Normal"), LOCTEXT("EffStrong", "Distressed") };
		for (int32 K = 0; K < UVentScreenViewModel::EffortLevels; ++K)
		{
			UVentG5Button* B = MakeButton(Tree, FString::Printf(TEXT("PatEffort%d"), K), PatEffort + K, Levels[K], 140.f, 44.f, 14.f, &UVentScreen::HandlePatientButton);
			PatientButtons.Add(B);
			AddH(Effort, B, K == 0 ? 0.f : 8.f);
		}
		AddV(P, Para(Tree, TEXT("PatEffortNote"), 13.f, InkLabel(), LOCTEXT("EffortNote",
			"The patient breathes at their own rate and effort. Each effort that reaches the Flowtrigger starts a breath: in (S)CMV and P-CMV a mandatory one, in SIMV and SPONT a supported one. Watch fTotal, fSpont and the Paw dip before each triggered breath.")), 10.f);
	}

	// Additions.
	{
		UVerticalBox* P = Page(TEXT("PageAdditions"));
		SighButton = MakeButton(Tree, TEXT("Sigh"), ToolSigh, LOCTEXT("SighOff", "Sigh: off"), 200.f, 52.f, 16.f, &UVentScreen::HandleToolButton);
		AddV(P, SighButton, 0.f, false, HAlign_Left);
		AddV(P, Para(Tree, TEXT("SighNote"), 14.f, InkLabel(), LOCTEXT("SighNote",
			"Sigh: every 50th mandatory breath is bigger, to open collapsed lung units: Vt +50% in volume modes, Pcontrol +10 cmH2O in pressure modes. Applies at once.")), 10.f);
	}

	// Modes.
	{
		UVerticalBox* P = Page(TEXT("PageModes"));
		UHorizontalBox* ModesRow = Row(Tree, TEXT("ModesRow"));
		AddV(P, ModesRow, 0.f);
		ModeButtons.Reset();
		const EVentMode Modes[] = { EVentMode::VolumeControl, EVentMode::PressureControl, EVentMode::SIMV, EVentMode::PSIMV, EVentMode::SPONT };
		for (int32 K = 0; K < UE_ARRAY_COUNT(Modes); ++K)
		{
			UVentG5Button* B = MakeButton(Tree, FString::Printf(TEXT("Mode%d"), K), static_cast<int32>(Modes[K]),
				UVentScreenViewModel::ModeDisplayName(Modes[K]), 128.f, 64.f, 18.f, &UVentScreen::HandleModeButton);
			ModeButtons.Add(B);
			AddH(ModesRow, B, K == 0 ? 0.f : 8.f);
		}
		ModeInfoText = Para(Tree, TEXT("ModeInfo"), 15.f);
		AddV(P, ModeInfoText, 14.f);
	}

	// Controls: every setting.
	{
		UVerticalBox* P = Page(TEXT("PageControls"));
		const EVentSetting Rows2[2][5] = {
			{ EVentSetting::TidalVolume, EVentSetting::InspPressure, EVentSetting::PressureSupport, EVentSetting::RespRate, EVentSetting::InspTime },
			{ EVentSetting::PEEP, EVentSetting::Oxygen, EVentSetting::FlowTrigger, EVentSetting::ETS, EVentSetting::Count } };
		for (int32 R = 0; R < 2; ++R)
		{
			UHorizontalBox* Line = Row(Tree, FString::Printf(TEXT("ControlsRow%d"), R));
			AddV(P, Line, R == 0 ? 0.f : 12.f);
			for (int32 K = 0; K < 5; ++K)
			{
				const EVentSetting S = Rows2[R][K];
				if (S == EVentSetting::Count)
				{
					continue;
				}
				const int32 Id = VentItem::FromSetting(S);
				ItemControls[Id] = MakeControl(Tree, FString::Printf(TEXT("Setting%d"), Id), true, 96.f, 96.f);
				AddH(Line, ItemControls[Id], K == 0 ? 0.f : 14.f);
			}
		}
		ControlsHintText = Para(Tree, TEXT("ControlsHint"), 14.f, InkLabel(), LOCTEXT("ControlsHint",
			"Touch a control, then turn the knob, use - / +, or type the value. Amber means it is waiting for Confirm. Faded controls are not used in the mode being set up."));
		AddV(P, ControlsHintText, 14.f);
	}

	// Alarms: every limit, with the monitored value between its low and high limits.
	{
		UVerticalBox* P = Page(TEXT("PageAlarms"));
		struct FRowDef { FText Name; EVentAlarmLimit Low; EVentAlarmLimit High; };
		const FRowDef Defs[] = {
			{ LOCTEXT("AlRowP", "Pressure (Ppeak)"), EVentAlarmLimit::PressureLow, EVentAlarmLimit::PressureHigh },
			{ LOCTEXT("AlRowVt", "Vt (VTE)"), EVentAlarmLimit::VtLow, EVentAlarmLimit::VtHigh },
			{ LOCTEXT("AlRowMV", "ExpMinVol"), EVentAlarmLimit::MinVolLow, EVentAlarmLimit::MinVolHigh },
			{ LOCTEXT("AlRowF", "fTotal"), EVentAlarmLimit::RateLow, EVentAlarmLimit::RateHigh } };
		AlarmCurrentReadouts.Reset();
		for (int32 K = 0; K < UE_ARRAY_COUNT(Defs); ++K)
		{
			UHorizontalBox* Line = Row(Tree, FString::Printf(TEXT("AlarmRow%d"), K));
			AddV(P, Line, K == 0 ? 0.f : 8.f);
			AddH(Line, Sized(Tree, *FString::Printf(TEXT("AlarmCap%d"), K), 150.f, -1.f, Caption(FString::Printf(TEXT("AlarmName%d"), K), Defs[K].Name)), 0.f, false, VAlign_Center);
			const int32 LowId = VentItem::FromLimit(Defs[K].Low), HighId = VentItem::FromLimit(Defs[K].High);
			ItemControls[LowId] = MakeControl(Tree, FString::Printf(TEXT("Limit%d"), LowId), false, 110.f, 60.f);
			AddH(Line, ItemControls[LowId], 0.f);
			UVentG5Readout* Now = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), *FString::Printf(TEXT("AlarmNow%d"), K));
			Now->SetLarge(false);
			AlarmCurrentReadouts.Add(Now);
			AddH(Line, Sized(Tree, *FString::Printf(TEXT("AlarmNowSize%d"), K), 190.f, -1.f, Now), 8.f, false, VAlign_Center);
			ItemControls[HighId] = MakeControl(Tree, FString::Printf(TEXT("Limit%d"), HighId), false, 110.f, 60.f);
			AddH(Line, ItemControls[HighId], 8.f);
		}
		UHorizontalBox* Apnea = Row(Tree, TEXT("AlarmRowApnea"));
		AddV(P, Apnea, 8.f);
		AddH(Apnea, Sized(Tree, TEXT("AlarmCapApnea"), 150.f, -1.f, Caption(TEXT("AlarmNameApnea"), LOCTEXT("AlRowApnea", "Apnea time"))), 0.f, false, VAlign_Center);
		const int32 ApneaId = VentItem::FromLimit(EVentAlarmLimit::ApneaTime);
		ItemControls[ApneaId] = MakeControl(Tree, FString::Printf(TEXT("Limit%d"), ApneaId), false, 110.f, 60.f);
		AddH(Apnea, ItemControls[ApneaId], 0.f);
		AddH(Apnea, Para(Tree, TEXT("AlarmNote"), 12.f, InkLabel(), LOCTEXT("AlarmNote", "Touch a limit and change it: it applies at once. The value between the limits is the latest measurement.")), 12.f, true, VAlign_Center);
	}

	// Monitoring: every monitored value in two columns.
	{
		UVerticalBox* P = Page(TEXT("PageMonitoring"));
		UHorizontalBox* Cols = Row(Tree, TEXT("MonCols"));
		AddV(P, Cols, 0.f, true);
		MonitoringReadouts.Reset();
		for (int32 C = 0; C < 2; ++C)
		{
			UVerticalBox* Col = Column(Tree, FString::Printf(TEXT("MonCol%d"), C));
			AddH(Cols, Col, C == 0 ? 0.f : 16.f, true);
			for (int32 K = 0; K < 8; ++K)
			{
				UVentG5Readout* R = Tree.ConstructWidget<UVentG5Readout>(UVentG5Readout::StaticClass(), *FString::Printf(TEXT("Mon%d"), C * 8 + K));
				R->SetLarge(false);
				AddV(Col, Sized(Tree, *FString::Printf(TEXT("MonSize%d"), C * 8 + K), -1.f, 54.f, R), 0.f);
				MonitoringReadouts.Add(R);
			}
		}
	}

	// Graphics: what the lower panels show.
	{
		UVerticalBox* P = Page(TEXT("PageGraphics"));
		GraphicsButtons.Reset();
		AddV(P, Caption(TEXT("GfxLeftCap"), LOCTEXT("GfxLeft", "Lower left panel")), 0.f);
		UHorizontalBox* LeftRow = Row(Tree, TEXT("GfxLeftRow"));
		AddV(P, LeftRow, 6.f);
		const FText LeftLabels[] = { LOCTEXT("GfxLung", "Dynamic Lung"), LOCTEXT("GfxStatus", "Vent Status") };
		for (int32 K = 0; K < UE_ARRAY_COUNT(LeftLabels); ++K)
		{
			UVentG5Button* B = MakeButton(Tree, FString::Printf(TEXT("GfxL%d"), K), GfxLowerLeft + K, LeftLabels[K], 170.f, 52.f, 16.f, &UVentScreen::HandleGraphicsButton);
			GraphicsButtons.Add(B);
			AddH(LeftRow, B, K == 0 ? 0.f : 8.f);
		}
		AddV(P, Caption(TEXT("GfxRightCap"), LOCTEXT("GfxRight", "Lower right graph")), 18.f);
		UHorizontalBox* RightRow = Row(Tree, TEXT("GfxRightRow"));
		AddV(P, RightRow, 6.f);
		const FText RightLabels[] = { LOCTEXT("GfxVolume", "Volume curve"), LOCTEXT("GfxPV", "P-V loop"), LOCTEXT("GfxFV", "F-V loop") };
		for (int32 K = 0; K < UE_ARRAY_COUNT(RightLabels); ++K)
		{
			UVentG5Button* B = MakeButton(Tree, FString::Printf(TEXT("GfxR%d"), K), GfxLowerRight + K, RightLabels[K], 170.f, 52.f, 16.f, &UVentScreen::HandleGraphicsButton);
			GraphicsButtons.Add(B);
			AddH(RightRow, B, K == 0 ? 0.f : 8.f);
		}
		AddV(P, Para(Tree, TEXT("GfxNote"), 13.f, InkLabel(), LOCTEXT("GfxNote",
			"Loops show the breath in progress over the one before it (faded). A P-V loop that flattens at the top suggests overdistension; a F-V loop whose expiratory limb does not return to zero flow shows air trapping (AutoPEEP).")), 14.f);
	}

	// Tools.
	{
		UVerticalBox* P = Page(TEXT("PageTools"));
		UHorizontalBox* ToolRow = Row(Tree, TEXT("ToolRow"));
		AddV(P, ToolRow, 0.f);
		O2Button = MakeButton(Tree, TEXT("ToolO2"), ToolO2, LOCTEXT("O2Enrich", "O2 enrichment"), 200.f, 56.f, 16.f, &UVentScreen::HandleToolButton);
		ManualBreathButton = MakeButton(Tree, TEXT("ToolManual"), ToolManual, LOCTEXT("ManualBreath", "Manual breath"), 200.f, 56.f, 16.f, &UVentScreen::HandleToolButton);
		AddH(ToolRow, O2Button, 0.f);
		AddH(ToolRow, ManualBreathButton, 10.f);
		ToolsText = Para(Tree, TEXT("ToolsText"), 15.f);
		AddV(P, ToolsText, 14.f);
	}

	// Events.
	{
		UVerticalBox* P = Page(TEXT("PageEvents"));
		EventsText = Para(Tree, TEXT("EventsText"), 13.f);
		AddV(P, EventsText, 0.f);
	}

	// System.
	{
		UVerticalBox* P = Page(TEXT("PageSystem"));
		SystemText = Para(Tree, TEXT("SystemText"), 15.f);
		AddV(P, SystemText, 0.f);
	}
}

void UVentScreen::BuildAdjustPanel(UWidgetTree& Tree)
{
	using namespace VentScreenLayout;
	AdjustPanel = Box(Tree, TEXT("Adjust"), Shade(ScreenBg(), 0.8f), 8.f, FMargin(10.f, 8.f), Ink(), 2.f);
	UVerticalBox* Col = Column(Tree, TEXT("AdjustColumn"));
	AdjustPanel->SetContent(Col);

	SelLabelText = Text(Tree, TEXT("SelLabel"), 16.f, true, Ink());
	SelLabelText->SetAutoWrapText(true);
	AddV(Col, SelLabelText, 0.f);
	SelValueBox = Box(Tree, TEXT("SelValueBox"), WellBg(), 6.f, FMargin(10.f, 2.f), WellEdge(), 1.f);
	AddV(Col, Sized(Tree, TEXT("SelValueSize"), -1.f, 62.f, SelValueBox), 6.f);
	UHorizontalBox* ValueRow = Row(Tree, TEXT("SelValueRow"));
	SelValueBox->SetContent(ValueRow);
	SelValueBox->SetVerticalAlignment(VAlign_Center);
	SelValueText = Text(Tree, TEXT("SelValue"), 40.f, true, Ink(), ETextJustify::Right);
	AddH(ValueRow, SelValueText, 0.f, true, VAlign_Center);
	SelUnitText = Text(Tree, TEXT("SelUnit"), 13.f, false, InkLabel());
	AddH(ValueRow, SelUnitText, 8.f, false, VAlign_Center);
	SelRangeText = Text(Tree, TEXT("SelRange"), 11.f, false, InkLabel());
	AddV(Col, SelRangeText, 2.f);

	UHorizontalBox* Steps = Row(Tree, TEXT("SelSteps"));
	AddV(Col, Steps, 6.f);
	AddH(Steps, MakeButton(Tree, TEXT("KeyMinus"), KeyMinus, FText::FromString(TEXT("-")), 109.f, 44.f, 24.f, &UVentScreen::HandleAdjustButton), 0.f);
	AddH(Steps, MakeButton(Tree, TEXT("KeyPlus"), KeyPlus, FText::FromString(TEXT("+")), 109.f, 44.f, 24.f, &UVentScreen::HandleAdjustButton), 8.f);

	const int32 Keys[4][3] = { { 7, 8, 9 }, { 4, 5, 6 }, { 1, 2, 3 }, { VentKey::Dot, 0, VentKey::Back } };
	for (int32 R = 0; R < 4; ++R)
	{
		UHorizontalBox* KeyRow = Row(Tree, FString::Printf(TEXT("KeyRow%d"), R));
		AddV(Col, KeyRow, R == 0 ? 8.f : 4.f);
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 Key = Keys[R][K];
			const FText Label = Key == VentKey::Dot ? FText::FromString(TEXT(".")) : Key == VentKey::Back ? LOCTEXT("KeyBack", "Del") : FText::AsNumber(Key);
			AddH(KeyRow, MakeButton(Tree, FString::Printf(TEXT("Key%d"), Key), Key, Label, 70.f, 44.f, 20.f, &UVentScreen::HandleAdjustButton), K == 0 ? 0.f : 6.f);
		}
	}
	UHorizontalBox* EnterRow = Row(Tree, TEXT("KeyEnterRow"));
	AddV(Col, EnterRow, 4.f);
	AddH(EnterRow, MakeButton(Tree, TEXT("KeyClear"), VentKey::Clear, LOCTEXT("KeyClear", "Clear"), 70.f, 44.f, 15.f, &UVentScreen::HandleAdjustButton), 0.f);
	AddH(EnterRow, MakeButton(Tree, TEXT("KeyEnter"), VentKey::Enter, LOCTEXT("KeyEnter", "Enter"), 146.f, 44.f, 17.f, &UVentScreen::HandleAdjustButton), 6.f);

	SelHintText = Text(Tree, TEXT("SelHint"), 12.f, false, InkLabel());
	SelHintText->SetAutoWrapText(true);
	AddV(Col, SelHintText, 8.f, true);
	AddV(Col, MakeButton(Tree, TEXT("KeyClose"), KeyClose, LOCTEXT("AdjustClose", "Close"), -1.f, 38.f, 15.f, &UVentScreen::HandleAdjustButton), 4.f);
}

UVentScreenViewModel* UVentScreen::ShownViewModel() const
{
	UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>();
	return VM ? VM : PreviewViewModel.Get();
}

void UVentScreen::NativeRefresh()
{
	using namespace VentScreenLayout;
	UVentScreenViewModel* Bound = GetViewModelAs<UVentScreenViewModel>();
	if (!Bound && !PreviewViewModel)
	{
		// Created here, not only at build time: a widget instanced from a built tree does not copy transient members.
		PreviewViewModel = NewObject<UVentScreenViewModel>(this, NAME_None, RF_Transient);
	}
	UVentScreenViewModel* VM = ShownViewModel();
	if (!VM)
	{
		return;
	}

	if (ModeText)
	{
		ModeText->SetText(VM->GetModeName());
		ModeText->SetColorAndOpacity(FSlateColor(VM->GetbModePending() ? Pending() : Ink()));
	}
	if (PatientText)
	{
		PatientText->SetText(VM->GetPatientGroup());
	}
	if (StatusText)
	{
		StatusText->SetText(Bound ? Bound->GetStatus() : LOCTEXT("NoSession", "OFF"));
	}

	// Children keep their own bindings; only (re)assign when the instance changes.
	auto Assign = [](UMedXRView* W, UMedXRViewModel* Sub)
	{
		if (W && W->GetViewModel() != Sub)
		{
			W->SetViewModel(Sub);
		}
	};
	auto AssignAll = [&Assign](const auto& Widgets, const TArray<UMedXRVitalViewModel*>& Subs)
	{
		for (int32 K = 0; K < Widgets.Num(); ++K)
		{
			Assign(Widgets[K], Subs.IsValidIndex(K) ? Subs[K] : nullptr);
		}
	};
	Assign(AlarmBar, VM->GetAlarm());
	AssignAll(MainReadouts, VM->GetMainMonitoring());
	AssignAll(SecondaryReadouts, VM->GetSecondaryMonitoring());
	AssignAll(Controls, VM->GetControls());
	AssignAll(MonitoringReadouts, VM->GetAllMonitoring());
	AssignAll(AlarmCurrentReadouts, TArray<UMedXRVitalViewModel*>{ VM->GetPeakPressure(), VM->GetTidalVolume(), VM->GetMinuteVolume(), VM->GetRespRate() });
	Assign(ComplianceReadout, VM->GetStaticCompliance());
	Assign(ResistanceReadout, VM->GetInspResistance());
	for (int32 K = 0; K < ItemControls.Num(); ++K)
	{
		Assign(ItemControls[K], VM->GetItem(K));
	}

	// Graphs and live panels.
	for (UVentG5Graph* G : Graphs)
	{
		if (G)
		{
			G->SetSource(Bound);
		}
	}
	if (LowerGraph)
	{
		const EVentLowerRight R = VM->GetLowerRight();
		LowerGraph->SetLoop(R == EVentLowerRight::PVLoop ? 1 : R == EVentLowerRight::FVLoop ? 2 : 0);
	}
	if (Lung)
	{
		Lung->SetScreenViewModel(Bound);
	}
	if (VentStatus)
	{
		VentStatus->SetScreenViewModel(Bound);
	}
	if (LowerLeftSwitcher)
	{
		LowerLeftSwitcher->SetActiveWidgetIndex(VM->GetLowerLeft() == EVentLowerLeft::VentStatus ? 1 : 0);
	}

	// Window.
	const EVentWindow Open = VM->GetOpenWindow();
	if (WindowPanel)
	{
		// Hidden, not collapsed: the adjust panel keeps its place beside the controls.
		WindowPanel->SetVisibility(Open == EVentWindow::None ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
	}
	if (WindowSwitcher && Open != EVentWindow::None)
	{
		WindowSwitcher->SetActiveWidgetIndex(static_cast<int32>(Open) - 1);
	}
	if (WindowTitle)
	{
		WindowTitle->SetText(WindowName(Open));
	}
	for (UVentG5Button* B : WindowTabs)
	{
		if (B)
		{
			B->SetActive(B->GetId() == static_cast<int32>(Open));
		}
	}
	for (UVentG5Button* B : ModeButtons)
	{
		if (B)
		{
			B->SetActive(B->GetId() == VM->GetActiveMode());
			B->SetPending(VM->GetbModePending() && B->GetId() == VM->GetPendingMode());
		}
	}
	for (UVentG5Button* B : GraphicsButtons)
	{
		if (B)
		{
			const int32 Id = B->GetId();
			B->SetActive(Id >= GfxLowerRight ? Id - GfxLowerRight == static_cast<int32>(VM->GetLowerRight()) : Id - GfxLowerLeft == static_cast<int32>(VM->GetLowerLeft()));
		}
	}
	for (UVentG5Button* B : PatientButtons)
	{
		if (B)
		{
			const int32 Id = B->GetId();
			B->SetActive(Id >= PatEffort ? Id - PatEffort == VM->GetPatientEffortLevel() : (Id == PatFemale) == VM->GetbFemale());
		}
	}
	if (SighButton)
	{
		SighButton->SetLabel(VM->GetbSighOn() ? LOCTEXT("SighOn", "Sigh: on") : LOCTEXT("SighOff", "Sigh: off"));
		SighButton->SetActive(VM->GetbSighOn());
	}
	if (O2Button)
	{
		O2Button->SetActive(VM->GetbO2Enrichment());
	}
	if (ModeInfoText)    ModeInfoText->SetText(VM->GetModeInfo());
	if (EventsText)      EventsText->SetText(VM->GetEventsText());
	if (SystemText)      SystemText->SetText(VM->GetSystemText());
	if (ToolsText)       ToolsText->SetText(VM->GetToolsText());
	if (PatientInfoText) PatientInfoText->SetText(VM->GetPatientInfo());

	// Adjust panel.
	const bool bSel = VM->HasSelection();
	if (AdjustPanel)
	{
		AdjustPanel->SetVisibility(bSel ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	}
	if (SelLabelText) SelLabelText->SetText(VM->GetSelLabel());
	if (SelUnitText)  SelUnitText->SetText(VM->GetSelUnit());
	if (SelRangeText) SelRangeText->SetText(VM->GetSelRange());
	if (SelHintText)  SelHintText->SetText(VM->GetSelHint());
	const bool bAmber = VM->GetbSelPending() || VM->GetbEntering();
	if (SelValueText)
	{
		SelValueText->SetText(VM->GetSelValue());
		SelValueText->SetColorAndOpacity(FSlateColor(bAmber ? PendingInk() : Ink()));
	}
	if (SelValueBox)
	{
		SelValueBox->SetBrush(Rounded(bAmber ? Pending() : WellBg(), 6.f, bAmber ? Pending() : WellEdge(), 1.f));
	}

	const bool bPending = Bound && Bound->CanConfirm();
	for (UButton* B : { CancelButton.Get(), ConfirmButton.Get() })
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

void UVentScreen::HandleItemPressed(int32 ItemId)
{
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		VM->SelectItem(ItemId);
	}
}

void UVentScreen::HandleWindowButton(int32 Window)
{
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		VM->ToggleWindow(static_cast<EVentWindow>(Window));
	}
}

void UVentScreen::HandleModeButton(int32 Mode)
{
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		VM->SelectMode(static_cast<EVentMode>(Mode));
	}
}

void UVentScreen::HandleAdjustButton(int32 Key)
{
	using namespace VentScreenLayout;
	UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>();
	if (!VM)
	{
		return;
	}
	switch (Key)
	{
	case KeyMinus: VM->StepSelected(-1); break;
	case KeyPlus:  VM->StepSelected(1); break;
	case KeyClose: VM->ClearSelection(); break;
	default:       VM->PressKey(Key); break;
	}
}

void UVentScreen::HandleGraphicsButton(int32 Choice)
{
	using namespace VentScreenLayout;
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		if (Choice >= GfxLowerRight)
		{
			VM->ChooseLowerRight(static_cast<EVentLowerRight>(Choice - GfxLowerRight));
		}
		else
		{
			VM->ChooseLowerLeft(static_cast<EVentLowerLeft>(Choice - GfxLowerLeft));
		}
	}
}

void UVentScreen::HandleToolButton(int32 Tool)
{
	using namespace VentScreenLayout;
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		switch (Tool)
		{
		case ToolO2:     VM->ToggleO2Enrichment(); break;
		case ToolManual: VM->ManualBreath(); break;
		case ToolSigh:   VM->ToggleSigh(); break;
		default: break;
		}
	}
}

void UVentScreen::HandlePatientButton(int32 Choice)
{
	using namespace VentScreenLayout;
	if (UVentScreenViewModel* VM = GetViewModelAs<UVentScreenViewModel>())
	{
		if (Choice >= PatEffort)
		{
			VM->ChoosePatientEffort(Choice - PatEffort);
		}
		else
		{
			VM->ChooseFemale(Choice == PatFemale);
		}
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
