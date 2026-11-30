#include "VentilatorActor.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "CableComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Interaction/MedXRDialComponent.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "MedXRVentSettings.h"
#include "MedXRVentilator.h"
#include "UI/VentGuideViewModel.h"
#include "UI/VentScreen.h"
#include "UI/VentScreenViewModel.h"
#include "UObject/ConstructorHelpers.h"
#include "VentilatorController.h"
#include "Widgets/MedXRView.h"
#include "World/MedXRPanelComponent.h"

namespace VentActorLayout
{
	// Housing: 40 cm wide (Y), 30 cm deep (X), 50 cm tall (Z), front face at +X, pivot on the floor of a cart top.
	constexpr float W = 40.f, D = 30.f, H = 50.f;

	// Screen panel: behind the back face, pivoted on its top edge (so it never moves when its content changes height).
	// The top edge sits 108 cm above the housing; the ~101 cm tall screen then clears the housing top by ~7 cm.
	constexpr float ScreenBehindCm = 10.f;
	constexpr float ScreenTopCm = 108.f;
	constexpr float ScreenTiltDeg = 8.f;

	// Guide panel: pivoted on its top edge (the StepCard is 206-323 px tall depending on the step, so it grows downwards
	// from a fixed top). Top-centre in the front plane, beside the +Y side, turned in towards
	// the learner. Its inner edge (y ~51 cm) is outside the screen's half-width (52 cm) and nearer the learner, so from
	// in front of the device the two never overlap; it stays about 1 m from a learner standing at the front.
	constexpr float GuideSideCm = 55.f;
	constexpr float GuideTopCm = 56.f; // top edge 56 cm above the housing: the card spans ~21-32 cm below that
	constexpr float GuideYawDeg = 25.f;
}

AVentilatorActor::AVentilatorActor()
{
	PrimaryActorTick.bCanEverTick = false;
	using namespace VentActorLayout;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Housing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Housing"));
	Housing->SetupAttachment(Root);
	Housing->SetStaticMesh(Cube.Object);
	Housing->SetRelativeLocation(FVector(0, 0, H * 0.5f));
	Housing->SetRelativeScale3D(FVector(D, W, H) / 100.f);
	Housing->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Controller = CreateDefaultSubobject<UVentilatorController>(TEXT("Controller"));

	// Screen: a 104 cm panel floating above and behind the housing, tilted back a little towards a standing learner.
	// UMedXRPanelComponent keeps its own 0.1 scale (1 px = 1 mm) and Visibility-only collision for the UI pointer.
	ScreenPanel = CreateDefaultSubobject<UMedXRPanelComponent>(TEXT("ScreenPanel"));
	ScreenPanel->SetupAttachment(Root);
	ScreenPanel->SetWidgetClass(UVentScreen::StaticClass());
	ScreenPanel->SetPivot(FVector2D(0.5f, 0.f)); // top-centre: alarms or setpoints that add height grow it downwards
	ScreenPanel->SetRelativeLocation(FVector(-D * 0.5f - ScreenBehindCm, 0, H + ScreenTopCm));
	ScreenPanel->SetRelativeRotation(FRotator(-ScreenTiltDeg, 0, 0));

	// Guide: the 52 cm StepCard to the learner's left of the device, turned in towards them.
	GuidePanel = CreateDefaultSubobject<UMedXRPanelComponent>(TEXT("GuidePanel"));
	GuidePanel->SetupAttachment(Root);
	GuidePanel->SetWidgetClass(UVentGuidePanel::StaticClass());
	GuidePanel->SetPivot(FVector2D(0.5f, 0.f)); // top-centre: a longer step grows the card downwards
	GuidePanel->SetRelativeLocation(FVector(D * 0.5f, W * 0.5f + GuideSideCm, H + GuideTopCm));
	GuidePanel->SetRelativeRotation(FRotator(0, -GuideYawDeg, 0));

	auto MakeDial = [&](const TCHAR* Name, const TCHAR* LabelName, float Y, TObjectPtr<UMedXRDialComponent>& OutDial, TObjectPtr<UTextRenderComponent>& OutLabel)
	{
		OutDial = CreateDefaultSubobject<UMedXRDialComponent>(Name);
		OutDial->SetupAttachment(Root);
		OutDial->SetStaticMesh(Cylinder.Object);
		OutDial->SetRelativeLocation(FVector(D * 0.5f + 1.5f, Y, H * 0.3f));
		OutDial->SetRelativeRotation(FRotator(-90, 0, 0)); // cylinder Z -> +X (out of the front face)
		OutDial->SetRelativeScale3D(FVector(0.05, 0.05, 0.03));
		OutDial->LocalAxis = FVector::UpVector;             // spin about the cylinder's own axis
		OutDial->SetCastShadow(false);

		OutLabel = CreateDefaultSubobject<UTextRenderComponent>(LabelName);
		OutLabel->SetupAttachment(Root);
		OutLabel->SetRelativeLocation(FVector(D * 0.5f + 0.2f, Y, H * 0.3f + 4.5f));
		OutLabel->SetHorizontalAlignment(EHTA_Center);
		OutLabel->SetWorldSize(1.6f);
	};
	MakeDial(TEXT("PrimaryDial"), TEXT("PrimaryLabel"), 0.f, PrimaryDial, PrimaryLabel);

	auto MakeButton = [&](const TCHAR* Name, float Y, TObjectPtr<UMedXRPokeButtonComponent>& OutButton)
	{
		OutButton = CreateDefaultSubobject<UMedXRPokeButtonComponent>(Name);
		OutButton->SetupAttachment(Root);
		OutButton->SetStaticMesh(Cylinder.Object);
		OutButton->SetRelativeLocation(FVector(D * 0.5f + 0.5f, Y, H * 0.12f));
		OutButton->SetRelativeRotation(FRotator(-90, 0, 0));
		OutButton->SetRelativeScale3D(FVector(0.03, 0.03, 0.01));
		OutButton->SetCastShadow(false);
	};
	MakeButton(TEXT("PowerButton"), -15.f, PowerButton);
	MakeButton(TEXT("StartStopButton"), -5.f, StartStopButton);
	MakeButton(TEXT("ModeButton"), 5.f, ModeButton);
	MakeButton(TEXT("ScenarioButton"), 15.f, ScenarioButton);

	ButtonLabels = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ButtonLabels"));
	ButtonLabels->SetupAttachment(Root);
	ButtonLabels->SetRelativeLocation(FVector(D * 0.5f + 0.2f, 0, H * 0.12f + 3.f));
	ButtonLabels->SetHorizontalAlignment(EHTA_Center);
	ButtonLabels->SetWorldSize(1.4f);
	ButtonLabels->SetText(NSLOCTEXT("MedXR", "VentButtons", "POWER      START/STOP      O2      SCENARIO"));

	// Breathing circuit: port on the right side, connector on a hose.
	CircuitPort = CreateDefaultSubobject<UMedXRSnapTargetComponent>(TEXT("CircuitPort"));
	CircuitPort->SetupAttachment(Root);
	CircuitPort->SetRelativeLocation(FVector(0, W * 0.5f + 3.f, H * 0.4f));
	CircuitPort->SetRelativeRotation(FRotator(0, 0, 90)); // connector axis along +Y
	CircuitPort->PosToleranceMm = 25.f;
	CircuitPort->RotToleranceDeg = 35.f;
	const FVector ConnectorScale(0.04, 0.04, 0.06);
	CircuitPort->SnappedScale = ConnectorScale;

	Connector = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Connector"));
	Connector->SetupAttachment(Root);
	Connector->SetStaticMesh(Cylinder.Object);
	Connector->SetRelativeLocation(FVector(0, W * 0.5f + 3.f, H * 0.4f));
	Connector->SetRelativeRotation(FRotator(0, 0, 90));
	Connector->SetRelativeScale3D(ConnectorScale);
	Connector->SetCastShadow(false);

	ConnectorGrab = CreateDefaultSubobject<UMedXRGrabbableComponent>(TEXT("ConnectorGrab"));
	ConnectorGrab->bLockWhenSnapped = false; // learners pull it off and push it back on
	ConnectorGrab->bAllowPrecision = false;
	ConnectorGrab->Priority = 5;

	// Cable Component for looks, socket snap for logic.
	Hose = CreateDefaultSubobject<UCableComponent>(TEXT("Hose"));
	Hose->SetupAttachment(Root);
	Hose->SetRelativeLocation(FVector(-D * 0.5f, W * 0.5f, H * 0.2f));
	Hose->CableLength = 70.f;
	Hose->NumSegments = 12;
	Hose->CableWidth = 2.2f;
	Hose->EndLocation = FVector::ZeroVector;
	Hose->SetCastShadow(false);
}

void AVentilatorActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ConnectorGrab->SetUpdatedPrimitive(Connector);
	ConnectorGrab->SnapTarget = CircuitPort;
	Hose->SetAttachEndToComponent(Connector);
}

void AVentilatorActor::BeginPlay()
{
	Super::BeginPlay();

	// Panels: the actor owns both viewmodels (the panels only display them).
	ScreenViewModel = NewObject<UVentScreenViewModel>(this);
	ScreenViewModel->InitializeViewModel(this);
	ScreenViewModel->SetController(Controller);
	MountScreen();
	ScreenPanel->SetRedrawHzOverride(GetDefault<UMedXRVentSettings>()->ScreenRedrawHz);
	GuidePanel->SetRedrawHzOverride(10.f); // mostly static step card; 10 Hz keeps button hover responsive
	ShowOnPanel(ScreenPanel, ScreenViewModel);

	GuideViewModel = NewObject<UVentGuideViewModel>(this);
	GuideViewModel->InitializeViewModel(this);
	GuideViewModel->SetHasScenario(Scenario != nullptr);
	GuideViewModel->SetController(Controller);
	GuideViewModel->OnRunScenario.AddUObject(this, &AVentilatorActor::StartScenario);
	ShowOnPanel(GuidePanel, GuideViewModel);

	ConfigureKnob();
	TintButtons();

	PrimaryDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandlePrimaryDial);
	PowerButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandlePower);
	StartStopButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleStartStop);
	ModeButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleO2);
	ScreenViewModel->OnAdjustTargetChanged.AddUObject(this, &AVentilatorActor::HandleAdjustTargetChanged);
	ScenarioButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleScenario);
	ConnectorGrab->OnSnapEvaluated.AddDynamic(this, &AVentilatorActor::HandleConnectorSnap);
	ConnectorGrab->OnUnsnapped.AddDynamic(this, &AVentilatorActor::HandleConnectorUnsnap);
	Controller->OnPendingChanged.AddDynamic(this, &AVentilatorActor::HandlePendingChanged);

	ConnectorGrab->SnapNow(); // start connected
	RefreshLabels();

	// Audio: bound after the initial connect so the level does not open with a connect click.
	ConnectorGrab->bPlayGrabSounds = false; // the circuit connect / disconnect cues speak for the connector
	Controller->OnCue.AddUObject(this, &AVentilatorActor::HandleCue);
	Controller->OnStateChanged.AddDynamic(this, &AVentilatorActor::HandleStateChanged);
	Controller->OnScenarioFinished.AddDynamic(this, &AVentilatorActor::HandleScenarioFinished);
	GetWorldTimerManager().SetTimer(AlarmAudioTimer, this, &AVentilatorActor::UpdateAlarmAudio, 0.25f, true);
}

FVector AVentilatorActor::GetDeviceSoundLocation() const
{
	return ScreenPanel ? ScreenPanel->GetComponentLocation() : GetActorLocation();
}

void AVentilatorActor::HandleCue(FName Cue)
{
	const bool bBreath = Cue == MedXRCue::BreathInhale || Cue == MedXRCue::BreathExhale;
	const bool bCircuit = Cue == MedXRCue::CircuitConnect || Cue == MedXRCue::CircuitDisconnect;
	// Breath and circuit sounds come from the patient connector; the rest from the device.
	const FVector Where = ((bBreath || bCircuit) && Connector) ? Connector->GetComponentLocation() : GetDeviceSoundLocation();
	if (bBreath && Controller && !Controller->IsCircuitConnected())
	{
		return; // no gas reaches the patient: the disconnect alarm is the sound to hear
	}
	UMedXRAudioSubsystem::PlayAt(this, Cue, Where);
}

void AVentilatorActor::HandleStateChanged(EVentState From, EVentState To)
{
	FName Cue;
	if (To == EVentState::Off)
	{
		Cue = MedXRCue::VentPowerOff;
	}
	else if (From == EVentState::Off)
	{
		Cue = MedXRCue::VentPowerOn;
	}
	else if (To == EVentState::Ventilating && From == EVentState::Standby)
	{
		Cue = MedXRCue::VentStart;
	}
	else if (To == EVentState::Standby)
	{
		Cue = MedXRCue::VentStop;
	}
	if (!Cue.IsNone())
	{
		UMedXRAudioSubsystem::PlayAt(this, Cue, GetDeviceSoundLocation());
	}
}

void AVentilatorActor::HandleScenarioFinished(int32 Responded, int32 Expected)
{
	UMedXRAudioSubsystem::Play(this, MedXRCue::SuccessFlourish);
}

void AVentilatorActor::UpdateAlarmAudio()
{
	if (!Controller)
	{
		return;
	}
	const bool bHasAlarms = Controller->GetActiveAlarms() != EVentAlarm::None;
	if (bHadAlarms && !bHasAlarms)
	{
		UMedXRAudioSubsystem::PlayAt(this, MedXRCue::AlarmCleared, GetDeviceSoundLocation());
	}
	bHadAlarms = bHasAlarms;

	const EVentAlarmPriority Priority = Controller->IsAlarmAudible() ? Controller->GetHighestAlarmPriority() : EVentAlarmPriority::None;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Priority != AlarmAudioPriority)
	{
		// Silenced, cleared or escalated: cut the current burst and start the new pattern straight away.
		if (UAudioComponent* Burst = AlarmAudio.Get())
		{
			Burst->Stop();
		}
		AlarmAudio.Reset();
		AlarmAudioPriority = Priority;
		NextAlarmBurst = Now;
	}
	if (Priority == EVentAlarmPriority::None || Now < NextAlarmBurst)
	{
		return;
	}
	// Burst repeat intervals in the IEC 60601-1-8 ranges; a low-priority advisory sounds once per change.
	const FName Cue = Priority == EVentAlarmPriority::High ? FName(MedXRCue::AlarmHigh)
	                : Priority == EVentAlarmPriority::Medium ? FName(MedXRCue::AlarmMedium) : FName(MedXRCue::AlarmLow);
	const double Interval = Priority == EVentAlarmPriority::High ? 6.5 : Priority == EVentAlarmPriority::Medium ? 7.0 : TNumericLimits<float>::Max();
	AlarmAudio = UMedXRAudioSubsystem::PlayAt(this, Cue, GetDeviceSoundLocation());
	NextAlarmBurst = Now + Interval;
}

void AVentilatorActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ScreenFitTimer);
	GetWorldTimerManager().ClearTimer(AlarmAudioTimer);
	if (Controller)
	{
		Controller->OnCue.RemoveAll(this);
	}
	if (UAudioComponent* Burst = AlarmAudio.Get())
	{
		Burst->Stop();
	}
	ShowOnPanel(ScreenPanel, nullptr);
	ShowOnPanel(GuidePanel, nullptr);
	if (ScreenViewModel)
	{
		ScreenViewModel->OnAdjustTargetChanged.RemoveAll(this);
		ScreenViewModel->DeinitializeViewModel();
		ScreenViewModel = nullptr;
	}
	if (GuideViewModel)
	{
		GuideViewModel->OnRunScenario.RemoveAll(this);
		GuideViewModel->DeinitializeViewModel();
		GuideViewModel = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AVentilatorActor::ShowOnPanel(UMedXRPanelComponent* Panel, UMedXRViewModel* ViewModel)
{
	if (!Panel)
	{
		return;
	}
	if (!Panel->GetUserWidgetObject())
	{
		Panel->InitWidget();
	}
	if (UMedXRView* View = Cast<UMedXRView>(Panel->GetUserWidgetObject()))
	{
		View->SetViewModel(ViewModel);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The knob and its label: they follow the control or alarm limit selected on the screen and show its pending value.

void AVentilatorActor::ConfigureKnob()
{
	float Value = 0.f;
	FMedXRDialRange Range;
	if (ScreenViewModel && ScreenViewModel->GetSelectedValue(Value, Range))
	{
		// Configure() moves the knob without broadcasting OnValueChanged, so this never loops back into the viewmodel.
		PrimaryDial->Configure(Range.AsRange(), Range.GetDetents(), Value);
	}
}

void AVentilatorActor::RefreshLabels()
{
	if (ScreenViewModel && ScreenViewModel->HasSelection())
	{
		// A trailing '?' marks a value that still needs Confirm on the screen.
		PrimaryLabel->SetText(FText::Format(NSLOCTEXT("MedXR", "VentKnobLabel", "{0} {1} {2}{3}"), ScreenViewModel->GetSelLabel(),
			ScreenViewModel->GetSelValue(), ScreenViewModel->GetSelUnit(), FText::FromString(ScreenViewModel->GetbSelPending() ? TEXT("?") : TEXT(""))));
	}
	else
	{
		PrimaryLabel->SetText(NSLOCTEXT("MedXR", "VentKnobIdle", "Touch a control on the screen"));
	}
}

void AVentilatorActor::HandlePendingChanged()
{
	// Propose, Confirm and Cancel all land here; Cancel turns the knob back to the applied value.
	const bool bPending = Controller && Controller->HasPending();
	if (bPending && !bHadPending)
	{
		UMedXRAudioSubsystem::PlayAt(this, MedXRCue::SettingPending, GetDeviceSoundLocation()); // first edit only, not every detent
	}
	bHadPending = bPending;
	ConfigureKnob();
	RefreshLabels();
}

void AVentilatorActor::HandleAdjustTargetChanged()
{
	ConfigureKnob();
	RefreshLabels();
}

void AVentilatorActor::HandlePrimaryDial(UMedXRDialComponent* Dial, float Value)
{
	if (ScreenViewModel)
	{
		ScreenViewModel->SetSelectedValue(Value);
	}
	RefreshLabels(); // immediate mode (bRequireConfirm off) and alarm limits fire no OnPendingChanged
}

void AVentilatorActor::HandleO2(UMedXRPokeButtonComponent* Button)
{
	Controller->ToggleO2Enrichment();
}

// ---------------------------------------------------------------------------------------------------------------------
// Buttons and circuit

void AVentilatorActor::HandlePower(UMedXRPokeButtonComponent* Button)
{
	Controller->TogglePower();
}

void AVentilatorActor::HandleStartStop(UMedXRPokeButtonComponent* Button)
{
	Controller->ToggleVentilation();
}

void AVentilatorActor::HandleScenario(UMedXRPokeButtonComponent* Button)
{
	StartScenario();
}

void AVentilatorActor::StartScenario()
{
	if (Scenario)
	{
		Controller->StartScenario(Scenario);
	}
}

void AVentilatorActor::HandleConnectorSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg)
{
	if (bSnapped)
	{
		Controller->SetCircuitConnected(true);
	}
}

void AVentilatorActor::HandleConnectorUnsnap(UMedXRGrabbableComponent* Grabbable)
{
	Controller->SetCircuitConnected(false);
}

void AVentilatorActor::TintButtons()
{
	// Engine basic-shape material: a single "Color" parameter. Each button gets its own instance.
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base)
	{
		return;
	}
	const TPair<UMedXRPokeButtonComponent*, FLinearColor> Buttons[] = {
		{ PowerButton, PowerColor }, { StartStopButton, StartStopColor }, { ModeButton, ModeColor }, { ScenarioButton, ScenarioColor } };
	for (const TPair<UMedXRPokeButtonComponent*, FLinearColor>& B : Buttons)
	{
		if (B.Key)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("Color"), B.Value);
			B.Key->SetMaterial(0, MID);
		}
	}
}

void AVentilatorActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	AttachScreenToSocket();
}

bool AVentilatorActor::AttachScreenToSocket()
{
	if (!Housing || !ScreenPanel || ScreenSocketName.IsNone() || !Housing->DoesSocketExist(ScreenSocketName))
	{
		return false; // placeholder housing: keep the floating screen
	}
	ScreenPanel->AttachToComponent(Housing, FAttachmentTransformRules::SnapToTargetNotIncludingScale, ScreenSocketName);
	ScreenPanel->SetPivot(FVector2D(0.5f, 0.5f));
	ScreenPanel->SetRelativeLocation(FVector(0.3f, 0.f, 0.f)); // just proud of the glass, so it never z-fights the printed image
	ScreenPanel->SetRelativeRotation(FRotator::ZeroRotator);
	FitMountedScreen();
	return true;
}

void AVentilatorActor::MountScreen()
{
	if (!AttachScreenToSocket())
	{
		return;
	}
	// The screen draws at its desired size, which grows when alarms appear: keep it inside the display. (World timer: pauses with the game, which is fine for a layout refit.)
	GetWorldTimerManager().SetTimer(ScreenFitTimer, this, &AVentilatorActor::FitMountedScreen, 0.5f, true);
	UE_LOG(LogMedXRVent, Log, TEXT("%s: ventilator screen mounted on socket %s (%.0f x %.0f cm box)."), *GetName(), *ScreenSocketName.ToString(), MountedScreenWidthCm, MountedScreenHeightCm);
}

void AVentilatorActor::FitMountedScreen()
{
	// The desired size actually drawn. Outside a game world (editor preview) it is only the placeholder DrawSize, so use the screen's nominal size.
	const UWorld* World = GetWorld();
	const FVector2D Draw = (World && World->IsGameWorld()) ? FVector2D(ScreenPanel->GetCurrentDrawSize()) : FVector2D::ZeroVector;
	const float WidthPx = Draw.X > 0 ? static_cast<float>(Draw.X) : UVentScreen::WidthPx;
	const float HeightPx = Draw.Y > 0 ? static_cast<float>(Draw.Y) : UVentScreen::HeightPx;
	const float CmPerPx = FMath::Min(MountedScreenWidthCm / WidthPx, MountedScreenHeightCm / HeightPx);
	if (!FMath::IsNearlyEqual(static_cast<float>(ScreenPanel->GetComponentScale().X), CmPerPx, 1e-4f))
	{
		ScreenPanel->SetWorldScale3D(FVector(CmPerPx));
	}
}
