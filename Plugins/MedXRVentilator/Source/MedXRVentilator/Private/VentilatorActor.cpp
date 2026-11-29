#include "VentilatorActor.h"

#include "CableComponent.h"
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
	MakeDial(TEXT("PrimaryDial"), TEXT("PrimaryLabel"), -12.f, PrimaryDial, PrimaryLabel);
	MakeDial(TEXT("PEEPDial"), TEXT("PEEPLabel"), 0.f, PEEPDial, PEEPLabel);
	MakeDial(TEXT("RateDial"), TEXT("RateLabel"), 12.f, RateDial, RateLabel);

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
	ButtonLabels->SetText(NSLOCTEXT("MedXR", "VentButtons", "POWER      START/STOP      MODE      SCENARIO"));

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

	ConfigureDials();
	TintButtons();

	PrimaryDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandlePrimaryDial);
	PEEPDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandlePEEPDial);
	RateDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandleRateDial);
	PowerButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandlePower);
	StartStopButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleStartStop);
	ModeButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleMode);
	ScenarioButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleScenario);
	ConnectorGrab->OnSnapEvaluated.AddDynamic(this, &AVentilatorActor::HandleConnectorSnap);
	ConnectorGrab->OnUnsnapped.AddDynamic(this, &AVentilatorActor::HandleConnectorUnsnap);
	Controller->OnPendingChanged.AddDynamic(this, &AVentilatorActor::HandlePendingChanged);

	ConnectorGrab->SnapNow(); // start connected
	RefreshLabels();
}

void AVentilatorActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ScreenFitTimer);
	ShowOnPanel(ScreenPanel, nullptr);
	ShowOnPanel(GuidePanel, nullptr);
	if (ScreenViewModel)
	{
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
// Dials and labels: they show what the device will do once confirmed (the pending values).

void AVentilatorActor::ConfigureDials()
{
	const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
	ConfigurePrimaryDial();
	// Configure() moves the knob without broadcasting OnValueChanged, so this never loops back into Adjust*.
	PEEPDial->Configure(S->PEEPRange.AsRange(), S->PEEPRange.GetDetents(), Controller->GetPendingPEEP());
	RateDial->Configure(S->RespRateRange.AsRange(), S->RespRateRange.GetDetents(), Controller->GetPendingRespRate());
}

void AVentilatorActor::ConfigurePrimaryDial()
{
	const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
	if (Controller->GetPendingPressureControl())
	{
		PrimaryDial->Configure(S->InspPressureRange.AsRange(), S->InspPressureRange.GetDetents(), Controller->GetPendingInspPressure());
	}
	else
	{
		PrimaryDial->Configure(S->TidalVolumeRange.AsRange(), S->TidalVolumeRange.GetDetents(), Controller->GetPendingTidalVolume());
	}
}

void AVentilatorActor::RefreshLabels()
{
	// A trailing '?' marks a value that still needs Confirm on the screen.
	auto Mark = [](bool bPending) { return bPending ? TEXT("?") : TEXT(""); };
	PrimaryLabel->SetText(Controller->GetPendingPressureControl()
		? FText::FromString(FString::Printf(TEXT("Pinsp %.0f%s"), Controller->GetPendingInspPressure(),
			Mark(Controller->IsInspPressurePending() || Controller->IsModePending())))
		: FText::FromString(FString::Printf(TEXT("Vt %.0f mL%s"), Controller->GetPendingTidalVolume(),
			Mark(Controller->IsTidalVolumePending() || Controller->IsModePending()))));
	PEEPLabel->SetText(FText::FromString(FString::Printf(TEXT("PEEP %.0f%s"), Controller->GetPendingPEEP(), Mark(Controller->IsPEEPPending()))));
	RateLabel->SetText(FText::FromString(FString::Printf(TEXT("RR %.0f%s"), Controller->GetPendingRespRate(), Mark(Controller->IsRespRatePending()))));
}

void AVentilatorActor::HandlePendingChanged()
{
	// Propose, Confirm and Cancel all land here; Cancel turns the knobs back to the applied values.
	ConfigureDials();
	RefreshLabels();
}

void AVentilatorActor::HandlePrimaryDial(UMedXRDialComponent* Dial, float Value)
{
	Controller->AdjustPrimary(Value);
	RefreshLabels(); // immediate mode (bRequireConfirm off) fires no OnPendingChanged
}

void AVentilatorActor::HandlePEEPDial(UMedXRDialComponent* Dial, float Value)
{
	Controller->AdjustPEEP(Value);
	RefreshLabels();
}

void AVentilatorActor::HandleRateDial(UMedXRDialComponent* Dial, float Value)
{
	Controller->AdjustRespRate(Value);
	RefreshLabels();
}

void AVentilatorActor::HandleMode(UMedXRPokeButtonComponent* Button)
{
	Controller->AdjustMode(!Controller->GetPendingPressureControl());
	ConfigurePrimaryDial(); // the primary dial now edits the other parameter
	RefreshLabels();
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
	const float HeightPx = Draw.Y > 0 ? static_cast<float>(Draw.Y) : UVentScreen::WidthPx;
	const float CmPerPx = FMath::Min(MountedScreenWidthCm / WidthPx, MountedScreenHeightCm / HeightPx);
	if (!FMath::IsNearlyEqual(static_cast<float>(ScreenPanel->GetComponentScale().X), CmPerPx, 1e-4f))
	{
		ScreenPanel->SetWorldScale3D(FVector(CmPerPx));
	}
}
