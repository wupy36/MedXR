#include "VentilatorActor.h"

#include "CableComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Interaction/MedXRDialComponent.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "MedXRVentSettings.h"
#include "UI/SVentScreen.h"
#include "UObject/ConstructorHelpers.h"
#include "VentilatorController.h"

namespace VentActorLayout
{
	// Housing: 40 cm wide (Y), 30 cm deep (X), 50 cm tall (Z), front face at +X, pivot on the floor of a cart top.
	constexpr float W = 40.f, D = 30.f, H = 50.f;
	const FVector2D ScreenPixels(1024, 600);
	constexpr float ScreenWorldWidthCm = 34.f;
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

	// Screen: upper front face, tilted back 10 deg.
	Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
	Screen->SetupAttachment(Root);
	Screen->SetWidgetSpace(EWidgetSpace::World);
	Screen->SetDrawSize(ScreenPixels);
	Screen->SetRelativeLocation(FVector(D * 0.5f + 0.3f, 0, H * 0.72f));
	Screen->SetRelativeRotation(FRotator(10, 0, 0));
	const float PxToCm = ScreenWorldWidthCm / ScreenPixels.X;
	Screen->SetRelativeScale3D(FVector(1, PxToCm, PxToCm));
	Screen->SetBlendMode(EWidgetBlendMode::Opaque);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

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

	const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
	const FVentSettings& Set = Controller->GetSettings();

	Screen->SetRedrawTime(1.f / FMath::Max(S->ScreenRedrawHz, 1.f));
	Screen->SetSlateWidget(SNew(SVentScreen).Controller(Controller.Get()).DrawSize(VentActorLayout::ScreenPixels));

	ConfigurePrimaryDial();
	PEEPDial->Configure(S->PEEPRange.AsRange(), S->PEEPRange.GetDetents(), Set.PEEP_cmH2O);
	RateDial->Configure(S->RespRateRange.AsRange(), S->RespRateRange.GetDetents(), Set.RespRate_bpm);

	PrimaryDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandlePrimaryDial);
	PEEPDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandlePEEPDial);
	RateDial->OnValueChanged.AddDynamic(this, &AVentilatorActor::HandleRateDial);
	PowerButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandlePower);
	StartStopButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleStartStop);
	ModeButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleMode);
	ScenarioButton->OnPressed.AddDynamic(this, &AVentilatorActor::HandleScenario);
	ConnectorGrab->OnSnapEvaluated.AddDynamic(this, &AVentilatorActor::HandleConnectorSnap);
	ConnectorGrab->OnUnsnapped.AddDynamic(this, &AVentilatorActor::HandleConnectorUnsnap);

	ConnectorGrab->SnapNow(); // start connected
	RefreshLabels();
}

void AVentilatorActor::ConfigurePrimaryDial()
{
	const UMedXRVentSettings* S = GetDefault<UMedXRVentSettings>();
	const FVentSettings& Set = Controller->GetSettings();
	if (Controller->IsPressureControl())
	{
		PrimaryDial->Configure(S->InspPressureRange.AsRange(), S->InspPressureRange.GetDetents(), Set.InspPressure_cmH2O);
	}
	else
	{
		PrimaryDial->Configure(S->TidalVolumeRange.AsRange(), S->TidalVolumeRange.GetDetents(), Set.TidalVolume_mL);
	}
}

void AVentilatorActor::RefreshLabels()
{
	const FVentSettings& Set = Controller->GetSettings();
	PrimaryLabel->SetText(Controller->IsPressureControl()
		? FText::FromString(FString::Printf(TEXT("Pinsp %.0f"), Set.InspPressure_cmH2O))
		: FText::FromString(FString::Printf(TEXT("Vt %.0f mL"), Set.TidalVolume_mL)));
	PEEPLabel->SetText(FText::FromString(FString::Printf(TEXT("PEEP %.0f"), Set.PEEP_cmH2O)));
	RateLabel->SetText(FText::FromString(FString::Printf(TEXT("RR %.0f"), Set.RespRate_bpm)));
}

void AVentilatorActor::HandlePrimaryDial(UMedXRDialComponent* Dial, float Value)
{
	if (Controller->IsPressureControl())
	{
		Controller->SetInspPressure(Value);
	}
	else
	{
		Controller->SetTidalVolume(Value);
	}
	RefreshLabels();
}

void AVentilatorActor::HandlePEEPDial(UMedXRDialComponent* Dial, float Value)
{
	Controller->SetPEEP(Value);
	RefreshLabels();
}

void AVentilatorActor::HandleRateDial(UMedXRDialComponent* Dial, float Value)
{
	Controller->SetRespRate(Value);
	RefreshLabels();
}

void AVentilatorActor::HandlePower(UMedXRPokeButtonComponent* Button)
{
	Controller->TogglePower();
}

void AVentilatorActor::HandleStartStop(UMedXRPokeButtonComponent* Button)
{
	Controller->ToggleVentilation();
}

void AVentilatorActor::HandleMode(UMedXRPokeButtonComponent* Button)
{
	Controller->SetPressureControl(!Controller->IsPressureControl());
	ConfigurePrimaryDial();
	RefreshLabels();
}

void AVentilatorActor::HandleScenario(UMedXRPokeButtonComponent* Button)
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
