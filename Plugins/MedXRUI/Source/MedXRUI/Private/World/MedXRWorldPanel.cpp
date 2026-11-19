#include "World/MedXRWorldPanel.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/MedXRPawn.h"
#include "Kismet/GameplayStatics.h"
#include "MVVMSubsystem.h"
#include "TimerManager.h"
#include "View/MVVMView.h"
#include "ViewModels/MedXRViewModel.h"
#include "Widgets/MedXRScreen.h"
#include "Widgets/MedXRView.h"
#include "World/MedXRPanelComponent.h"

AMedXRWorldPanel::AMedXRWorldPanel()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	Panel = CreateDefaultSubobject<UMedXRPanelComponent>(TEXT("Panel"));
	RootComponent = Panel;
}

void AMedXRWorldPanel::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Before the component's BeginPlay, which creates the widget from this class.
	// Left alone when unset, so a class set on the component directly still works.
	if (WidgetClass)
	{
		Panel->SetWidgetClass(WidgetClass);
	}
	Panel->SetCurved(bCurved, CurveArcAngle);
}

void AMedXRWorldPanel::BeginPlay()
{
	Super::BeginPlay();

	if (ViewModel)
	{
		// SetViewModel/CreateViewModel ran before BeginPlay; the widget exists only now.
		ApplyViewModelToWidget();
	}
	else if (ViewModelClass)
	{
		CreateViewModel(ViewModelClass);
	}

	SetActorTickEnabled(bFacePlayer);

	if (bPlaceInFrontOfPlayer)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AMedXRWorldPanel::PlaceInFrontOfPlayer);
	}
}

void AMedXRWorldPanel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SwapViewModel(nullptr, false);
	Super::EndPlay(EndPlayReason);
}

void AMedXRWorldPanel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector Eyes;
	FRotator ViewRotation;
	if (bFacePlayer && GetPlayerEyes(Eyes, ViewRotation))
	{
		TurnToFace(Eyes);
	}
}

UUserWidget* AMedXRWorldPanel::GetWidget() const
{
	return Panel->GetUserWidgetObject();
}

void AMedXRWorldPanel::SetViewModel(UMedXRViewModel* InViewModel)
{
	SwapViewModel(InViewModel, false);
}

UMedXRViewModel* AMedXRWorldPanel::CreateViewModel(TSubclassOf<UMedXRViewModel> InClass)
{
	if (!InClass)
	{
		SwapViewModel(nullptr, false);
		return nullptr;
	}
	UMedXRViewModel* NewViewModel = NewObject<UMedXRViewModel>(this, InClass);
	NewViewModel->InitializeViewModel(this);
	SwapViewModel(NewViewModel, true);
	return NewViewModel;
}

void AMedXRWorldPanel::SetWidgetClass(TSubclassOf<UUserWidget> InWidgetClass)
{
	WidgetClass = InWidgetClass;
	// After BeginPlay this recreates the widget synchronously.
	Panel->SetWidgetClass(WidgetClass);
	ApplyViewModelToWidget();
}

void AMedXRWorldPanel::SwapViewModel(UMedXRViewModel* InViewModel, bool bOwned)
{
	UMedXRViewModel* Old = ViewModel;
	const bool bOwnedOld = bOwnsViewModel;

	ViewModel = InViewModel;
	bOwnsViewModel = bOwned && InViewModel;
	// Widget lets go of the old viewmodel before it is deinitialised.
	ApplyViewModelToWidget();

	if (Old && Old != InViewModel && bOwnedOld)
	{
		Old->DeinitializeViewModel();
	}
}

void AMedXRWorldPanel::ApplyViewModelToWidget()
{
	UUserWidget* Widget = GetWidget();
	if (UMedXRView* View = Cast<UMedXRView>(Widget))
	{
		View->SetViewModel(ViewModel);
	}
	else if (UMedXRScreen* Screen = Cast<UMedXRScreen>(Widget))
	{
		Screen->SetViewModel(ViewModel);
	}
	else if (Widget && ViewModel)
	{
		if (UMVVMView* MVVMView = UMVVMSubsystem::GetViewFromUserWidget(Widget))
		{
			MVVMView->SetViewModelByClass(ViewModel);
		}
	}
}

void AMedXRWorldPanel::SetFacePlayer(bool bInFacePlayer)
{
	bFacePlayer = bInFacePlayer;
	if (HasActorBegunPlay())
	{
		SetActorTickEnabled(bFacePlayer);
	}
}

void AMedXRWorldPanel::PlaceInFrontOfPlayer()
{
	FVector Eyes;
	FRotator ViewRotation;
	if (!GetPlayerEyes(Eyes, ViewRotation))
	{
		return;
	}

	// Level direction, so looking down at the floor does not put the panel there.
	FVector Forward = FRotator(0.0, ViewRotation.Yaw, 0.0).Vector();
	SetActorLocation(Eyes + Forward * PlacementDistance - FVector::UpVector * PlacementDrop);
	TurnToFace(Eyes);
}

bool AMedXRWorldPanel::GetPlayerEyes(FVector& OutLocation, FRotator& OutRotation) const
{
	if (const AMedXRPawn* Pawn = Cast<AMedXRPawn>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FTransform View = Pawn->GetViewTransform();
		OutLocation = View.GetLocation();
		OutRotation = View.Rotator();
		return true;
	}
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}
	return false;
}

void AMedXRWorldPanel::TurnToFace(const FVector& EyeLocation)
{
	// The widget's front faces +X: point +X at the eyes, yaw only.
	FVector ToEyes = EyeLocation - GetActorLocation();
	ToEyes.Z = 0.0;
	if (ToEyes.SizeSquared() > KINDA_SMALL_NUMBER)
	{
		SetActorRotation(FRotator(0.0, ToEyes.Rotation().Yaw, 0.0));
	}
}
