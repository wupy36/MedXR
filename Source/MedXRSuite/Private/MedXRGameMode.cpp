#include "MedXRGameMode.h"

#include "CommonInputModeTypes.h"
#include "Components/InputComponent.h"
#include "Components/WidgetInteractionComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IHeadMountedDisplay.h"
#include "IXRTrackingSystem.h"
#include "StereoRendering.h"
#include "TimerManager.h"
#include "Input/CommonUIActionRouterBase.h"
#include "InputCoreTypes.h"
#include "Interaction/MedXRPawn.h"
#include "Kismet/GameplayStatics.h"
#include "MedXRSettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "Training/MedXRTrainingSubsystem.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/Screens/MedXRScreenHost.h"
#include "World/MedXRWorldPanel.h"

DEFINE_LOG_CATEGORY_STATIC(LogMedXRGame, Log, All);

namespace
{
	/** Arm's reach for poking and close enough to beat every station panel (>= 85 cm). 52 cm wide at 60 cm is ~47 degrees. */
	constexpr float PauseMenuDistanceCm = 60.f;
	/** Closest the menu comes when something in the room is nearer than PauseMenuDistanceCm. */
	constexpr float PauseMenuMinDistanceCm = 35.f;
	/** Gap kept in front of whatever the view trace hit. */
	constexpr float PauseMenuClearanceCm = 8.f;
	/** Slightly below the eyes, so it reads like a held tablet. */
	constexpr float PauseMenuDropCm = 10.f;

	/** Degrees per mouse axis unit, the engine's default controller yaw/pitch input scale. */
	constexpr float DesktopLookDegPerUnit = 2.5f;

	/** Same test as UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled, which lives in the XRBase plugin. */
	bool IsHMDEnabled()
	{
		IHeadMountedDisplay* HMD = (GEngine && GEngine->XRSystem.IsValid()) ? GEngine->XRSystem->GetHMDDevice() : nullptr;
		return HMD && HMD->IsHMDEnabled();
	}
}

AMedXRGameMode::AMedXRGameMode()
{
	DefaultPawnClass = AMedXRPawn::StaticClass();
}

void AMedXRGameMode::StartPlay()
{
	// Before Super::StartPlay dispatches BeginPlay, so station actors can log from their own BeginPlay.
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		const FString StationName = GetStationName();
		if (!StationName.IsEmpty())
		{
			Logger->BeginSession(StationName);
		}
	}
	Super::StartPlay();

	// Every level is entered through TravelTo's fade-out; fade back in from the backdrop colour.
	if (const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		Training->FadeIn(this);
	}
}

void AMedXRGameMode::BeginPlay()
{
	Super::BeginPlay();

	// At BeginPlay an installed OpenXR runtime can still report an enabled HMD in desktop PIE; decide a tick later.
	GetWorldTimerManager().SetTimerForNextTick(this, &AMedXRGameMode::SetUpLocalPlayer);
}

void AMedXRGameMode::SetUpLocalPlayer()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		UE_LOG(LogMedXRGame, Warning, TEXT("No local player controller; skipping input setup."));
		return;
	}
	if (AMedXRPawn* Pawn = Cast<AMedXRPawn>(PC->GetPawn()))
	{
		Pawn->OnReturnToHubRequested.AddUniqueDynamic(this, &AMedXRGameMode::HandleReturnToHub);
		Pawn->OnMenuRequested.AddUniqueDynamic(this, &AMedXRGameMode::TogglePause);
	}

	// VR only when the headset is enabled and actually rendering in stereo (VR Preview or a device build).
	const bool bStereo = GEngine && GEngine->StereoRenderingDevice.IsValid() && GEngine->StereoRenderingDevice->IsStereoEnabled();
	const bool bVR = IsHMDEnabled() && bStereo;
	UE_LOG(LogMedXRGame, Log, TEXT("Input mode: %s (HMD enabled %d, stereo %d)."), bVR ? TEXT("VR") : TEXT("desktop"), IsHMDEnabled(), bStereo);
	if (!bVR)
	{
		ConfigureDesktopInput(*PC);
	}
}

FString AMedXRGameMode::GetStationName() const
{
	FString Map = UGameplayStatics::GetCurrentLevelName(this, true);
	return Map.Equals(TEXT("Hub"), ESearchCase::IgnoreCase) ? FString() : Map;
}

void AMedXRGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->EndSession();
	}
	Super::EndPlay(Reason);
}

// ---- Pause menu ----

void AMedXRGameMode::TogglePause()
{
	if (bPauseMenuOpen)
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AMedXRGameMode::OpenPauseMenu()
{
	if (bPauseMenuOpen)
	{
		return;
	}

	if (!PausePanel)
	{
		// Deferred, so the widget class is in place before the panel component's BeginPlay creates the widget.
		PausePanel = GetWorld()->SpawnActorDeferred<AMedXRWorldPanel>(AMedXRWorldPanel::StaticClass(), FTransform::Identity,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!PausePanel)
		{
			UE_LOG(LogMedXRGame, Error, TEXT("Pause menu: could not spawn the panel."));
			return;
		}
		PausePanel->SetWidgetClass(UMedXRPauseHost::StaticClass());
		PausePanel->FinishSpawning(FTransform::Identity);
	}
	else
	{
		PausePanel->SetActorHiddenInGame(false);
		PausePanel->SetActorEnableCollision(true);
	}

	// A fresh viewmodel each time: Context and bInHub are computed in InitializeViewModel.
	// CreateViewModel deinitialises the previous one, and its command bindings go with it.
	UMedXRPauseViewModel* ViewModel = Cast<UMedXRPauseViewModel>(PausePanel->CreateViewModel(UMedXRPauseViewModel::StaticClass()));
	if (ViewModel)
	{
		ViewModel->OnResume.AddUObject(this, &AMedXRGameMode::HandlePauseResume);
		ViewModel->OnRestart.AddUObject(this, &AMedXRGameMode::HandlePauseRestart);
		ViewModel->OnReturnToHub.AddUObject(this, &AMedXRGameMode::HandlePauseReturnToHub);
		ViewModel->OnGuidesChanged.AddUObject(this, &AMedXRGameMode::HandlePauseGuidesChanged);
		if (const AMedXRPawn* Pawn = GetMedXRPawn())
		{
			ViewModel->SetbGuidesOn(Pawn->AreGuidesOn());
		}
	}

	PlacePauseMenu();

	if (!UGameplayStatics::SetGamePaused(this, true))
	{
		UE_LOG(LogMedXRGame, Warning, TEXT("Pause menu: the game could not be paused; showing the menu anyway."));
	}
	bPauseMenuOpen = true;
	ApplyDesktopInputConfig(true);
	UE_LOG(LogMedXRGame, Log, TEXT("Pause menu opened."));
}

void AMedXRGameMode::ClosePauseMenu()
{
	if (!bPauseMenuOpen)
	{
		return;
	}
	bPauseMenuOpen = false;

	UGameplayStatics::SetGamePaused(this, false);
	if (PausePanel)
	{
		// Hidden components still block traces, so collision goes off too: the pointer must not hit an invisible menu.
		PausePanel->SetActorHiddenInGame(true);
		PausePanel->SetActorEnableCollision(false);
	}
	ApplyDesktopInputConfig(false);
	UE_LOG(LogMedXRGame, Log, TEXT("Pause menu closed."));
}

void AMedXRGameMode::HandlePauseResume()
{
	ClosePauseMenu();
}

void AMedXRGameMode::HandlePauseRestart()
{
	ClosePauseMenu();
	UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this);
	if (Training && Training->GetCurrentModule())
	{
		Training->RestartCurrentModule();
	}
	else
	{
		UE_LOG(LogMedXRGame, Warning, TEXT("Pause menu: Restart with no current module; ignored."));
	}
}

void AMedXRGameMode::HandlePauseReturnToHub()
{
	ClosePauseMenu();
	HandleReturnToHub();
}

void AMedXRGameMode::HandlePauseGuidesChanged()
{
	const UMedXRPauseViewModel* ViewModel = PausePanel ? PausePanel->GetViewModelAs<UMedXRPauseViewModel>() : nullptr;
	AMedXRPawn* Pawn = GetMedXRPawn();
	if (ViewModel && Pawn)
	{
		Pawn->SetGuidesOn(ViewModel->GetbGuidesOn());
	}
}

void AMedXRGameMode::PlacePauseMenu()
{
	FVector Eyes;
	FRotator ViewRotation;
	if (const AMedXRPawn* Pawn = GetMedXRPawn())
	{
		const FTransform View = Pawn->GetViewTransform();
		Eyes = View.GetLocation();
		ViewRotation = View.Rotator();
	}
	else if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->GetPlayerViewPoint(Eyes, ViewRotation);
	}
	else
	{
		return;
	}

	// Level direction, so looking at the floor or ceiling does not put the menu there.
	const FVector Forward = FRotator(0.0, ViewRotation.Yaw, 0.0).Vector();
	const FVector Down = FVector::DownVector * PauseMenuDropCm;

	// Station panels and devices may still sit nearer than the default distance: come in front of the first hit.
	float Distance = PauseMenuDistanceCm;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MedXRPauseMenuPlacement), false);
	Params.AddIgnoredActor(PausePanel);
	Params.AddIgnoredActor(GetMedXRPawn());
	FHitResult Hit;
	const FVector Start = Eyes + Down;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Forward * (PauseMenuDistanceCm + PauseMenuClearanceCm), ECC_Visibility, Params))
	{
		Distance = FMath::Max(PauseMenuMinDistanceCm, Hit.Distance - PauseMenuClearanceCm);
	}

	// The widget's front faces +X: turn +X back towards the player, yaw only so the text stays upright.
	PausePanel->SetActorLocationAndRotation(Start + Forward * Distance, FRotator(0.0, ViewRotation.Yaw + 180.0, 0.0));
}

AMedXRPawn* AMedXRGameMode::GetMedXRPawn() const
{
	return Cast<AMedXRPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
}

// ----

void AMedXRGameMode::HandleReturnToHub()
{
	// The subsystem clears the current module, fades out and travels (and unpauses first).
	// TravelTo silently does nothing without a HubLevel setting, so keep the direct path as a fallback.
	UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this);
	if (Training && !GetDefault<UMedXRSettings>()->HubLevel.IsNull())
	{
		Training->ReturnToHub();
		return;
	}
	UE_LOG(LogMedXRGame, Warning, TEXT("Return to hub: no training subsystem or HubLevel setting; opening the Hub map directly."));
	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/MedXR/Maps/Hub")));
}

void AMedXRGameMode::ConfigureDesktopInput(APlayerController& PC)
{
	bDesktop = true;
	PC.SetShowMouseCursor(true);

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PC.SetInputMode(InputMode);
	ApplyDesktopInputConfig(false);

	// Escape toggles the pause menu in standalone. In PIE the editor takes Escape (stop PIE), so M does too.
	DesktopInput = NewObject<UInputComponent>(this, TEXT("MedXRDesktopInput"));
	DesktopInput->BindKey(EKeys::Escape, IE_Pressed, this, &AMedXRGameMode::TogglePause).bExecuteWhenPaused = true;
	DesktopInput->BindKey(EKeys::M, IE_Pressed, this, &AMedXRGameMode::TogglePause).bExecuteWhenPaused = true;
	DesktopInput->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AMedXRGameMode::HandleDesktopClickPressed).bExecuteWhenPaused = true;
	DesktopInput->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AMedXRGameMode::HandleDesktopClickReleased).bExecuteWhenPaused = true;
	// Right-drag look. Only the right button turns the camera, so left click stays free for panels.
	DesktopInput->BindAxisKey(EKeys::MouseX, this, &AMedXRGameMode::HandleDesktopLookX).bExecuteWhenPaused = true;
	DesktopInput->BindAxisKey(EKeys::MouseY, this, &AMedXRGameMode::HandleDesktopLookY).bExecuteWhenPaused = true;
	PC.PushInputComponent(DesktopInput);

	// World panels are clicked through a widget interaction component, never the OS cursor directly.
	// Mouse source: the component deprojects the first local player's cursor and traces TraceChannel itself.
	if (APawn* Pawn = PC.GetPawn())
	{
		DesktopPointer = NewObject<UWidgetInteractionComponent>(Pawn, TEXT("DesktopPointer"));
		DesktopPointer->InteractionSource = EWidgetInteractionSource::Mouse;
		DesktopPointer->PointerIndex = 2; // the hand pointers are 0 and 1 of the same virtual user
		DesktopPointer->VirtualUserIndex = 0;
		DesktopPointer->TraceChannel = ECC_Visibility; // what UMedXRPanelComponent blocks
		DesktopPointer->InteractionDistance = GetDefault<UMedXRSettings>()->PointerMaxDistanceCm;
		DesktopPointer->bShowDebug = false;
		DesktopPointer->PrimaryComponentTick.bTickEvenWhenPaused = true; // the pause menu must be clickable
		DesktopPointer->SetupAttachment(Pawn->GetRootComponent());
		DesktopPointer->RegisterComponent();
	}

	UE_LOG(LogMedXRGame, Log, TEXT("No HMD: desktop input (mouse pointer on world panels, GameAndUI; Escape/M = pause menu)."));
}

void AMedXRGameMode::HandleDesktopClickPressed()
{
	if (DesktopPointer && DesktopPointer->IsOverHitTestVisibleWidget())
	{
		DesktopPointer->PressPointerKey(EKeys::LeftMouseButton);
		bDesktopPointerPressed = true;
	}
}

void AMedXRGameMode::HandleDesktopClickReleased()
{
	if (DesktopPointer && bDesktopPointerPressed)
	{
		DesktopPointer->ReleasePointerKey(EKeys::LeftMouseButton);
	}
	bDesktopPointerPressed = false;
}

void AMedXRGameMode::HandleDesktopLookX(float Value)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AMedXRPawn* Pawn = GetMedXRPawn();
	if (Value != 0.f && PC && Pawn && PC->IsInputKeyDown(EKeys::RightMouseButton))
	{
		Pawn->AddDesktopLook(Value * DesktopLookDegPerUnit, 0.f);
	}
}

void AMedXRGameMode::HandleDesktopLookY(float Value)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AMedXRPawn* Pawn = GetMedXRPawn();
	if (Value != 0.f && PC && Pawn && PC->IsInputKeyDown(EKeys::RightMouseButton))
	{
		Pawn->AddDesktopLook(0.f, Value * DesktopLookDegPerUnit); // mouse up = look up
	}
}

void AMedXRGameMode::ApplyDesktopInputConfig(bool bMenuOpen) const
{
	if (!bDesktop)
	{
		return; // in the headset the widget interaction rays drive the UI; there is no cursor to configure
	}
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	if (!Router)
	{
		return;
	}
	// "All", not "Menu": Menu would block the game input component, and with it Escape/M closing the menu.
	// Open: capture only during right-drag (look); left clicks reach the desktop pointer without capturing the mouse.
	const FUIInputConfig Config = bMenuOpen
		? FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringRightMouseDown, EMouseLockMode::DoNotLock, false)
		: FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, EMouseLockMode::DoNotLock, false);
	Router->SetActiveUIInputConfig(Config, this);
}
