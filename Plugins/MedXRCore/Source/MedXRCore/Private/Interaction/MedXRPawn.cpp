#include "Interaction/MedXRPawn.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetInteractionComponent.h"
#include "Training/MedXRTrainingSubsystem.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/TextRenderComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "HeadMountedDisplayTypes.h"
#include "Input/MedXRControllerInputSource.h"
#include "Input/MedXRHandTrackingInputSource.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Interaction/MedXRInteractorComponent.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "MotionControllerComponent.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "UObject/ConstructorHelpers.h"

AMedXRPawn::AMedXRPawn()
{
	PrimaryActorTick.bCanEverTick = true; // X/Y menu button and the optional input debug readout
	PrimaryActorTick.bTickEvenWhenPaused = true;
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

	// Quest 3 (Touch Plus) controller models from the Meta XR plugin, authored at the OpenXR grip pose.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftTouch(TEXT("/OculusXR/Meshes/LeftMetaQuestTouchPlus.LeftMetaQuestTouchPlus"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RightTouch(TEXT("/OculusXR/Meshes/RightMetaQuestTouchPlus.RightMetaQuestTouchPlus"));
	// The models ride on motion controller components (grip source) rather than the interactor, so they get the
	// render-thread late update and sit exactly where Meta's own samples put them.
	LeftGrip = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("LeftGrip"));
	LeftGrip->SetupAttachment(VROrigin);
	LeftGrip->SetTrackingMotionSource(FName(TEXT("LeftGrip")));
	RightGrip = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("RightGrip"));
	RightGrip->SetupAttachment(VROrigin);
	RightGrip->SetTrackingMotionSource(FName(TEXT("RightGrip")));

	auto MakeController = [&](const TCHAR* Name, const TCHAR* HintName, UMedXRInteractorComponent* Parent, UStaticMesh* Mesh,
		TObjectPtr<UStaticMeshComponent>& OutModel, TObjectPtr<UTextRenderComponent>& OutHint)
	{
		OutModel = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		OutModel->SetupAttachment(Parent == LeftInteractor ? static_cast<USceneComponent*>(LeftGrip) : RightGrip);
		OutModel->SetStaticMesh(Mesh);
		OutModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		OutModel->SetCastShadow(false);
		OutModel->SetVisibility(false);

		OutHint = CreateDefaultSubobject<UTextRenderComponent>(HintName);
		OutHint->SetupAttachment(Parent);
		OutHint->SetRelativeLocation(FVector(2, 0, 7));
		OutHint->SetRelativeRotation(FRotator(0, 180, 0)); // face back towards the learner
		OutHint->SetHorizontalAlignment(EHTA_Center);
		OutHint->SetWorldSize(1.2f);
		OutHint->SetTextRenderColor(FColor::White);
		OutHint->SetText(NSLOCTEXT("MedXR", "TriggerHint", "Trigger: grab / press"));
		OutHint->SetVisibility(false);
	};
	MakeController(TEXT("LeftController"), TEXT("LeftHint"), LeftInteractor, LeftTouch.Object, LeftController, LeftHint);
	MakeController(TEXT("RightController"), TEXT("RightHint"), RightInteractor, RightTouch.Object, RightController, RightHint);

	// World-space UI: one ray per hand. The interactor drives press/release and haptics.
	auto MakePointer = [&](const TCHAR* Name, const TCHAR* RayName, int32 PointerIndex, UMedXRInteractorComponent* Parent,
		TObjectPtr<UWidgetInteractionComponent>& OutPointer, TObjectPtr<UStaticMeshComponent>& OutRay)
	{
		OutPointer = CreateDefaultSubobject<UWidgetInteractionComponent>(Name);
		OutPointer->SetupAttachment(Parent);
		OutPointer->PointerIndex = PointerIndex;  // each hand is its own pointer for the same virtual user
		OutPointer->VirtualUserIndex = 0;
		OutPointer->TraceChannel = ECC_Visibility;
		OutPointer->bShowDebug = false;

		OutRay = CreateDefaultSubobject<UStaticMeshComponent>(RayName);
		OutRay->SetupAttachment(OutPointer);
		OutRay->SetStaticMesh(Cylinder.Object);
		OutRay->SetRelativeRotation(FRotator(-90, 0, 0)); // cylinder Z -> pointer +X
		OutRay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		OutRay->SetCastShadow(false);
		OutRay->SetVisibility(false);
	};
	MakePointer(TEXT("LeftPointer"), TEXT("LeftRay"), 0, LeftInteractor, LeftPointer, LeftRay);
	MakePointer(TEXT("RightPointer"), TEXT("RightRay"), 1, RightInteractor, RightPointer, RightRay);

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
	MakeButton(TEXT("MenuButton"), TEXT("MenuLabel"), FVector(0, -2.0, 0), NSLOCTEXT("MedXR", "Menu", "Menu"), MenuButton, MenuLabel);
	MakeButton(TEXT("ToggleButton"), TEXT("ToggleLabel"), FVector(0, 2.0, 0), NSLOCTEXT("MedXR", "Guides", "Guides"), ToggleButton, ToggleLabel);
	ToggleButton->bToggle = true;
	ToggleButton->bToggledOn = true;
	MenuButton->bWorksWhilePaused = true; // it opens and closes the pause menu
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
		DesktopLook = FRotator(FMath::Clamp(DesktopDefaultPitchDeg, -DesktopMaxPitchDeg, DesktopMaxPitchDeg), 0.0, 0.0);
		Camera->SetRelativeRotation(DesktopLook);
	}

	if (!ControllerSource)
	{
		CreateInputSources();
	}

	MenuButton->OnPressed.AddDynamic(this, &AMedXRPawn::HandleMenuPressed);
	ToggleButton->OnPressed.AddDynamic(this, &AMedXRPawn::HandleTogglePressed);

	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	for (UWidgetInteractionComponent* Pointer : { LeftPointer.Get(), RightPointer.Get() })
	{
		Pointer->InteractionDistance = Settings->PointerMaxDistanceCm;
		Pointer->SetRelativeRotation(FRotator(Settings->PointerPitchOffsetDeg, 0, 0));
	}
	LeftInteractor->SetWidgetPointer(LeftPointer, LeftRay);
	RightInteractor->SetWidgetPointer(RightPointer, RightRay);

	for (UStaticMeshComponent* Model : { LeftController.Get(), RightController.Get() })
	{
		Model->SetRelativeLocationAndRotation(Settings->ControllerModelOffset, Settings->ControllerModelRotation);
	}

	// Wrist buttons off: the X/Y controller button opens the menu instead (the Guides toggle lives in the menu too).
	if (!Settings->bShowWristMenu)
	{
		WristMenu->SetVisibility(false, /*bPropagateToChildren*/ true);
		MenuButton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ToggleButton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Settings->bShowTrackedHandMesh && UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		CreateTrackedHandMeshes();
	}
	for (UMedXRInteractorComponent* Interactor : { LeftInteractor.Get(), RightInteractor.Get() })
	{
		Interactor->OnInputSourceChanged.AddDynamic(this, &AMedXRPawn::HandleInputSourceChanged);
		Interactor->OnGrabPressed.AddUObject(this, &AMedXRPawn::HandleGrabPressed);
		RefreshHandVisuals(Interactor);
	}

	StandingOriginZ = VROrigin->GetRelativeLocation().Z;
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		ApplyComfort(Training->GetComfort());
		ComfortHandle = Training->OnComfortChanged.AddUObject(this, &AMedXRPawn::ApplyComfort);
	}
}

void AMedXRPawn::ApplyComfort(const FMedXRComfortSettings& Comfort)
{
	// Seated: lift the tracking origin so a seated learner sees the stations at standing height.
	FVector Origin = VROrigin->GetRelativeLocation();
	Origin.Z = StandingOriginZ + ((Comfort.bSeated && UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled()) ? GetDefault<UMedXRSettings>()->SeatedHeightOffsetCm : 0.f);
	VROrigin->SetRelativeLocation(Origin);

	// Wrist menu on the non-dominant wrist, mirrored, so the dominant hand presses it.
	UMedXRInteractorComponent* WristHand = Comfort.bLeftHanded ? RightInteractor.Get() : LeftInteractor.Get();
	if (WristMenu->GetAttachParent() != WristHand)
	{
		WristMenu->AttachToComponent(WristHand, FAttachmentTransformRules::KeepRelativeTransform);
	}
	const float Side = Comfort.bLeftHanded ? -1.f : 1.f;
	WristMenu->SetRelativeLocation(FVector(-6, 4 * Side, 3));
	WristMenu->SetRelativeRotation(FRotator(0, 90 * Side, 0));
}

void AMedXRPawn::AddDesktopLook(float YawDeg, float PitchDeg)
{
	if (UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled())
	{
		return;
	}
	DesktopLook.Yaw = FRotator::NormalizeAxis(DesktopLook.Yaw + YawDeg);
	DesktopLook.Pitch = FMath::Clamp(DesktopLook.Pitch + PitchDeg, -DesktopMaxPitchDeg, DesktopMaxPitchDeg);
	Camera->SetRelativeRotation(DesktopLook);
}

FTransform AMedXRPawn::GetViewTransform() const
{
	return Camera->GetComponentTransform();
}

bool AMedXRPawn::AreGuidesOn() const
{
	return ToggleButton->bToggledOn;
}

void AMedXRPawn::SetGuidesOn(bool bOn)
{
	if (ToggleButton->bToggledOn != bOn)
	{
		ToggleButton->bToggledOn = bOn;
		HandleTogglePressed(ToggleButton);
	}
}

void AMedXRPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Interactors hold raw pointers to the sources; clear them before the sources go away.
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		Training->OnComfortChanged.Remove(ComfortHandle);
	}
	LeftInteractor->SetInputSources(nullptr, nullptr);
	RightInteractor->SetInputSources(nullptr, nullptr);
	ControllerInput = nullptr;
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
	Bindings.Menu        = Load(Settings->MenuAction);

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

	TUniquePtr<FMedXRControllerInputSource> NewControllerSource = MakeUnique<FMedXRControllerInputSource>(PC, Bindings);
	ControllerInput = NewControllerSource.Get();
	ControllerSource = MoveTemp(NewControllerSource);
	HandSource = MakeUnique<FMedXRHandTrackingInputSource>(PC);

	LeftInteractor->SetInputSources(ControllerSource.Get(), HandSource.Get());
	RightInteractor->SetInputSources(ControllerSource.Get(), HandSource.Get());
}

UMedXRInteractorComponent* AMedXRPawn::GetInteractor(EControllerHand Hand) const
{
	return Hand == EControllerHand::Left ? LeftInteractor.Get() : RightInteractor.Get();
}

void AMedXRPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// X or Y (left controller) toggles the menu. Ticks while paused, so the same button closes it.
	if (ControllerInput)
	{
		const bool bDown = ControllerInput->ReadMenu() > 0.5f;
		if (bDown && !bMenuKeyDown)
		{
			UE_LOG(LogMedXRCore, Log, TEXT("Menu button (X/Y) pressed."));
			PlayMenuCue();
			OnMenuRequested.Broadcast();
		}
		bMenuKeyDown = bDown;
	}

	FitTrackedHandMesh(LeftHandMesh.Get(), EControllerHand::Left);
	FitTrackedHandMesh(RightHandMesh.Get(), EControllerHand::Right);

	// Meta's hand mesh loads once the XR session is up; swap the placeholder sphere for it when it arrives.
	const bool bLeftReady = LeftHandMesh.IsValid() && LeftHandMesh->GetSkinnedAsset() != nullptr;
	const bool bRightReady = RightHandMesh.IsValid() && RightHandMesh->GetSkinnedAsset() != nullptr;
	if (bLeftReady != bLeftHandMeshReady)
	{
		bLeftHandMeshReady = bLeftReady;
		UE_LOG(LogMedXRCore, Log, TEXT("Tracked hand mesh (left) %s."), bLeftReady ? TEXT("ready") : TEXT("lost"));
		RefreshHandVisuals(LeftInteractor);
	}
	if (bRightReady != bRightHandMeshReady)
	{
		bRightHandMeshReady = bRightReady;
		UE_LOG(LogMedXRCore, Log, TEXT("Tracked hand mesh (right) %s."), bRightReady ? TEXT("ready") : TEXT("lost"));
		RefreshHandVisuals(RightInteractor);
	}

	if (!GetDefault<UMedXRSettings>()->bShowInputDebug)
	{
		return;
	}
	// Debug readout replaces the hint text and stays visible on both hands.
	LeftHint->SetText(FText::FromString(LeftInteractor->GetDebugString()));
	RightHint->SetText(FText::FromString(RightInteractor->GetDebugString()));
	LeftHint->SetVisibility(true);
	RightHint->SetVisibility(true);
}

void AMedXRPawn::HandleInputSourceChanged(UMedXRInteractorComponent* Interactor, FName NewSource)
{
	RefreshHandVisuals(Interactor);
}

void AMedXRPawn::HandleGrabPressed(UMedXRInteractorComponent* Interactor)
{
	if (!Interactor->IsUsingController())
	{
		return;
	}
	(Interactor == LeftInteractor ? bLeftHintDone : bRightHintDone) = true;
	RefreshHandVisuals(Interactor);
}

void AMedXRPawn::RefreshHandVisuals(UMedXRInteractorComponent* Interactor)
{
	const bool bLeft = Interactor == LeftInteractor;
	UStaticMeshComponent* Model = bLeft ? LeftController.Get() : RightController.Get();
	UStaticMeshComponent* Sphere = bLeft ? LeftVisual.Get() : RightVisual.Get();
	UTextRenderComponent* Hint = bLeft ? LeftHint.Get() : RightHint.Get();
	const bool bController = Interactor->IsUsingController() && Model->GetStaticMesh() != nullptr;
	const bool bHintDone = bLeft ? bLeftHintDone : bRightHintDone;
	USkinnedMeshComponent* HandMesh = (bLeft ? LeftHandMesh : RightHandMesh).Get();
	const bool bHandMeshReady = HandMesh && HandMesh->GetSkinnedAsset() != nullptr;

	Model->SetVisibility(bController);
	// Hand tracking: Meta's hand mesh when it has loaded (it also hides itself on low tracking confidence), else the sphere.
	Sphere->SetVisibility(!bController && !bHandMeshReady);
	if (HandMesh)
	{
		HandMesh->SetVisibility(!bController);
	}
	Hint->SetVisibility(bController && !bHintDone && GetDefault<UMedXRSettings>()->bShowControllerHints);
}

void AMedXRPawn::CreateTrackedHandMeshes()
{
	UClass* HandClass = FindObject<UClass>(nullptr, TEXT("/Script/OculusXRInput.OculusXRHandComponent"));
	if (!HandClass || !HandClass->IsChildOf(USkinnedMeshComponent::StaticClass()))
	{
		UE_LOG(LogMedXRCore, Log, TEXT("Meta XR hand component not available; hand tracking keeps the placeholder spheres."));
		return;
	}

	UMaterialInterface* Material = GetDefault<UMedXRSettings>()->TrackedHandMaterial.LoadSynchronous();

	auto SetEnum = [](UObject* Obj, FName Prop, int64 Value)
	{
		if (FEnumProperty* P = FindFProperty<FEnumProperty>(Obj->GetClass(), Prop))
		{
			P->GetUnderlyingProperty()->SetIntPropertyValue(P->ContainerPtrToValuePtr<void>(Obj), Value);
		}
		else
		{
			UE_LOG(LogMedXRCore, Warning, TEXT("OculusXRHandComponent has no enum property %s."), *Prop.ToString());
		}
	};

	auto Make = [&](const TCHAR* Name, USceneComponent* Grip, int64 HandType) -> USkinnedMeshComponent*
	{
		USkinnedMeshComponent* Mesh = NewObject<USkinnedMeshComponent>(this, HandClass, Name);
		// EOculusXRHandType: None = 0, HandLeft = 1, HandRight = 2.
		SetEnum(Mesh, TEXT("SkeletonType"), HandType);
		SetEnum(Mesh, TEXT("MeshType"), HandType);
		if (Material)
		{
			if (FObjectProperty* P = FindFProperty<FObjectProperty>(HandClass, TEXT("MaterialOverride")))
			{
				P->SetObjectPropertyValue_InContainer(Mesh, Material);
			}
		}
		Mesh->SetupAttachment(Grip);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		AddInstanceComponent(Mesh);
		return Mesh;
	};

	// The grip motion controllers are not tracked under hand tracking, so the meshes hang off the origin and
	// FitTrackedHandMesh places them on the tracked hand every frame.
	LeftHandMesh = Make(TEXT("LeftTrackedHand"), VROrigin, 1);
	RightHandMesh = Make(TEXT("RightTrackedHand"), VROrigin, 2);
	UE_LOG(LogMedXRCore, Log, TEXT("Meta XR tracked hand meshes created."));
}

void AMedXRPawn::FitTrackedHandMesh(USkinnedMeshComponent* Mesh, EControllerHand Hand)
{
	// Meta's component poses the fingers but takes its placement from its parent. Place it by matching four rigid
	// palm points of the posed mesh (component space) to the same tracked joints (world space): wrist, index,
	// middle and little-finger knuckles. Bone indices follow Meta's hand skeleton (EHandBoneId).
	constexpr int32 BoneWrist = 0, BoneIndex1 = 6, BoneMiddle1 = 9, BonePinky1 = 16;
	if (!Mesh || !Mesh->GetSkinnedAsset() || Mesh->GetNumBones() <= BonePinky1 || !Mesh->IsVisible())
	{
		return;
	}

	FXRHandTrackingState S;
	UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this, EXRSpaceType::UnrealWorldSpace, Hand, S);
	if (!S.bValid || S.TrackingStatus == ETrackingStatus::NotTracked || S.HandKeyLocations.Num() < EHandKeypointCount)
	{
		return;
	}

	auto MakeFrame = [](const FVector& Wrist, const FVector& Index, const FVector& Middle, const FVector& Little, FTransform& Out) -> bool
	{
		const FVector X = (Middle - Wrist).GetSafeNormal();
		const FVector Across = Index - Little;
		const FVector Z = FVector::CrossProduct(X, Across).GetSafeNormal();
		if (X.IsNearlyZero() || Z.IsNearlyZero())
		{
			return false;
		}
		const FVector Y = FVector::CrossProduct(Z, X);
		Out = FTransform(FMatrix(X, Y, Z, Wrist));
		return true;
	};

	const FTransform Identity = FTransform::Identity;
	FTransform MeshFrame, TrackedFrame;
	const bool bMesh = MakeFrame(
		Mesh->GetBoneTransform(BoneWrist, Identity).GetLocation(),
		Mesh->GetBoneTransform(BoneIndex1, Identity).GetLocation(),
		Mesh->GetBoneTransform(BoneMiddle1, Identity).GetLocation(),
		Mesh->GetBoneTransform(BonePinky1, Identity).GetLocation(), MeshFrame);
	const bool bTracked = MakeFrame(
		S.HandKeyLocations[(int32)EHandKeypoint::Wrist],
		S.HandKeyLocations[(int32)EHandKeypoint::IndexProximal],
		S.HandKeyLocations[(int32)EHandKeypoint::MiddleProximal],
		S.HandKeyLocations[(int32)EHandKeypoint::LittleProximal], TrackedFrame);
	if (bMesh && bTracked)
	{
		// World = Component * ... : solve Component so that MeshFrame (in component space) lands on TrackedFrame.
		FTransform World = MeshFrame.Inverse() * TrackedFrame;
		World.SetScale3D(Mesh->GetComponentScale());
		Mesh->SetWorldTransform(World);
	}
}

void AMedXRPawn::HandleMenuPressed(UMedXRPokeButtonComponent* Button)
{
	PlayMenuCue();
	OnMenuRequested.Broadcast();
}

void AMedXRPawn::PlayMenuCue() const
{
	// The menu pauses the game, so a request while paused closes it.
	const UWorld* World = GetWorld();
	UMedXRAudioSubsystem::Play(this, (World && World->IsPaused()) ? MedXRCue::MenuClose : MedXRCue::MenuOpen);
}

void AMedXRPawn::HandleTogglePressed(UMedXRPokeButtonComponent* Button)
{
	UMedXRAudioSubsystem::Play(this, Button->bToggledOn ? MedXRCue::ToggleOn : MedXRCue::ToggleOff);
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("WristToggle"), Button->bToggledOn ? TEXT("On") : TEXT("Off"));
	}
	OnWristToggleChanged.Broadcast(Button->bToggledOn);
}
