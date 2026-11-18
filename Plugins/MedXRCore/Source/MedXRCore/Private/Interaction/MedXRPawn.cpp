#include "Interaction/MedXRPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Input/MedXRControllerInputSource.h"
#include "Input/MedXRHandTrackingInputSource.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Interaction/MedXRInteractorComponent.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "UObject/ConstructorHelpers.h"

AMedXRPawn::AMedXRPawn()
{
	PrimaryActorTick.bCanEverTick = false;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	VROrigin = CreateDefaultSubobject<USceneComponent>(TEXT("VROrigin"));
	SetRootComponent(VROrigin);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(VROrigin);
	Camera->bLockToHmd = true;

	auto MakeHand = [&](const TCHAR* Name, const TCHAR* VisualName, EControllerHand Hand, TObjectPtr<UMedXRInteractorComponent>& OutInteractor, TObjectPtr<UStaticMeshComponent>& OutVisual)
	{
		OutInteractor = CreateDefaultSubobject<UMedXRInteractorComponent>(Name);
		OutInteractor->SetupAttachment(VROrigin);
		OutInteractor->Hand = Hand;

		// Placeholder hand: a 3 cm sphere at the grip pose. Swap for a hand mesh in a Blueprint child.
		OutVisual = CreateDefaultSubobject<UStaticMeshComponent>(VisualName);
		OutVisual->SetupAttachment(OutInteractor);
		OutVisual->SetStaticMesh(Sphere.Object);
		OutVisual->SetRelativeScale3D(FVector(0.03));
		OutVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		OutVisual->SetCastShadow(false);
	};
	MakeHand(TEXT("LeftInteractor"), TEXT("LeftVisual"), EControllerHand::Left, LeftInteractor, LeftVisual);
	MakeHand(TEXT("RightInteractor"), TEXT("RightVisual"), EControllerHand::Right, RightInteractor, RightVisual);

	// Wrist menu: world-scale buttons on the inside of the left wrist, pressed by the right hand.
	WristMenu = CreateDefaultSubobject<USceneComponent>(TEXT("WristMenu"));
	WristMenu->SetupAttachment(LeftInteractor);
	WristMenu->SetRelativeLocation(FVector(-6, 4, 3));
	WristMenu->SetRelativeRotation(FRotator(0, 90, 0));

	auto MakeButton = [&](const TCHAR* Name, const TCHAR* LabelName, const FVector& Offset, const FText& Text, TObjectPtr<UMedXRPokeButtonComponent>& OutButton, TObjectPtr<UTextRenderComponent>& OutLabel)
	{
		OutButton = CreateDefaultSubobject<UMedXRPokeButtonComponent>(Name);
		OutButton->SetupAttachment(WristMenu);
		OutButton->SetStaticMesh(Cylinder.Object);
		OutButton->SetRelativeLocation(Offset);
		OutButton->SetRelativeRotation(FRotator(-90, 0, 0)); // cylinder +Z -> menu +X (towards the viewer)
		OutButton->SetRelativeScale3D(FVector(0.025, 0.025, 0.008));
		OutButton->SetCastShadow(false);

		OutLabel = CreateDefaultSubobject<UTextRenderComponent>(LabelName);
		OutLabel->SetupAttachment(WristMenu);
		OutLabel->SetRelativeLocation(Offset + FVector(0.5, 0, 2.0));
		OutLabel->SetHorizontalAlignment(EHTA_Center);
		OutLabel->SetWorldSize(1.0f);
		OutLabel->SetText(Text);
	};
	MakeButton(TEXT("HubButton"), TEXT("HubLabel"), FVector(0, -2.0, 0), NSLOCTEXT("MedXR", "Hub", "Hub"), HubButton, HubLabel);
	MakeButton(TEXT("ToggleButton"), TEXT("ToggleLabel"), FVector(0, 2.0, 0), NSLOCTEXT("MedXR", "Guides", "Guides"), ToggleButton, ToggleLabel);
	ToggleButton->bToggle = true;
	ToggleButton->bToggledOn = true;
}

void AMedXRPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	CreateInputSources();
}

void AMedXRPawn::BeginPlay()
{
	Super::BeginPlay();

	if (UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
	}
	else
	{
		Camera->SetRelativeLocation(FVector(0, 0, DesktopEyeHeightCm));
	}

	if (!ControllerSource)
	{
		CreateInputSources();
	}

	HubButton->OnPressed.AddDynamic(this, &AMedXRPawn::HandleHubPressed);
	ToggleButton->OnPressed.AddDynamic(this, &AMedXRPawn::HandleTogglePressed);
}

void AMedXRPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Interactors hold raw pointers to the sources; clear them before the sources go away.
	LeftInteractor->SetInputSources(nullptr, nullptr);
	RightInteractor->SetInputSources(nullptr, nullptr);
	ControllerSource.Reset();
	HandSource.Reset();
	Super::EndPlay(EndPlayReason);
}

void AMedXRPawn::CreateInputSources()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	LoadedInputAssets.Reset();

	auto Load = [this](const TSoftObjectPtr<UInputAction>& Soft) -> const UInputAction*
	{
		UInputAction* IA = Soft.IsNull() ? nullptr : Soft.LoadSynchronous();
		if (IA)
		{
			LoadedInputAssets.Add(IA);
		}
		return IA;
	};

	FMedXRControllerBindings Bindings;
	Bindings.SelectLeft  = Load(Settings->SelectLeftAction);
	Bindings.SelectRight = Load(Settings->SelectRightAction);
	Bindings.GripLeft    = Load(Settings->GripLeftAction);
	Bindings.GripRight   = Load(Settings->GripRightAction);

	if (UInputMappingContext* IMC = Settings->HandsMappingContext.IsNull() ? nullptr : Settings->HandsMappingContext.LoadSynchronous())
	{
		LoadedInputAssets.Add(IMC);
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (!Subsystem->HasMappingContext(IMC))
				{
					Subsystem->AddMappingContext(IMC, 0);
				}
			}
		}
	}
	else
	{
		UE_LOG(LogMedXRCore, Warning, TEXT("MedXR: Enhanced Input assets not found; using raw OpenXR key fallback. Run Content/Python/medxr_bootstrap.py once in the editor."));
	}

	ControllerSource = MakeUnique<FMedXRControllerInputSource>(PC, Bindings);
	HandSource = MakeUnique<FMedXRHandTrackingInputSource>(PC);

	LeftInteractor->SetInputSources(ControllerSource.Get(), HandSource.Get());
	RightInteractor->SetInputSources(ControllerSource.Get(), HandSource.Get());
}

UMedXRInteractorComponent* AMedXRPawn::GetInteractor(EControllerHand Hand) const
{
	return Hand == EControllerHand::Left ? LeftInteractor.Get() : RightInteractor.Get();
}

void AMedXRPawn::HandleHubPressed(UMedXRPokeButtonComponent* Button)
{
	OnReturnToHubRequested.Broadcast();
}

void AMedXRPawn::HandleTogglePressed(UMedXRPokeButtonComponent* Button)
{
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("WristToggle"), Button->bToggledOn ? TEXT("On") : TEXT("Off"));
	}
	OnWristToggleChanged.Broadcast(Button->bToggledOn);
}
