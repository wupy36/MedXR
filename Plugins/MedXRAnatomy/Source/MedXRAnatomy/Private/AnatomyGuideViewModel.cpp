#include "AnatomyGuideViewModel.h"

#include "AnatomyAssemblyActor.h"
#include "AnatomyAssemblyDefinition.h"
#include "AnatomyPartActor.h"
#include "Engine/World.h"
#include "MedXRAnatomy.h"
#include "TimerManager.h"
#include "Training/MedXRModuleDef.h"
#include "Training/MedXRTrainingSubsystem.h"
#include "ViewModels/MedXRHubViewModels.h"

#define LOCTEXT_NAMESPACE "MedXRAnatomyGuide"

namespace AnatomyGuide
{
	constexpr float PollSeconds = 0.25f;
}

void UAnatomyGuideViewModel::InitializeViewModel(UObject* Context)
{
	Super::InitializeViewModel(Context);
	Unbind();

	PrimaryHandle = Step->OnPrimary.AddUObject(this, &UAnatomyGuideViewModel::HandlePrimary);
	SecondaryHandle = Step->OnSecondary.AddUObject(this, &UAnatomyGuideViewModel::HandleSecondary);

	AAnatomyAssemblyActor* A = Cast<AAnatomyAssemblyActor>(Context);
	if (!A)
	{
		UE_LOG(LogMedXRAnatomy, Warning, TEXT("Anatomy guide viewmodel needs an AAnatomyAssemblyActor context, got %s"), *GetNameSafe(Context));
		return;
	}
	Assembly = A;
	A->OnSnapStateChanged.AddDynamic(this, &UAnatomyGuideViewModel::HandleSnapStateChanged);
	A->OnPartGrabbed.AddDynamic(this, &UAnatomyGuideViewModel::HandlePartGrabbed);
	A->OnAssemblyCompleted.AddDynamic(this, &UAnatomyGuideViewModel::HandleCompleted);
	A->OnAssemblyStateChanged.AddDynamic(this, &UAnatomyGuideViewModel::HandleAssemblyStateChanged);
	RefreshFromAssembly();
}

void UAnatomyGuideViewModel::DeinitializeViewModel()
{
	Unbind();
	Super::DeinitializeViewModel();
}

void UAnatomyGuideViewModel::Unbind()
{
	UpdatePolling(false);
	Step->OnPrimary.Remove(PrimaryHandle);
	Step->OnSecondary.Remove(SecondaryHandle);
	PrimaryHandle.Reset();
	SecondaryHandle.Reset();
	if (AAnatomyAssemblyActor* A = Assembly.Get())
	{
		A->OnSnapStateChanged.RemoveAll(this);
		A->OnPartGrabbed.RemoveAll(this);
		A->OnAssemblyCompleted.RemoveAll(this);
		A->OnAssemblyStateChanged.RemoveAll(this);
	}
	Assembly.Reset();
	FocusPart.Reset();
}

// ---- Events ----

void UAnatomyGuideViewModel::HandleSnapStateChanged(AAnatomyPartActor* Part, int32 PartIndex, EAnatomySnapState NewState, EAnatomySnapState OldState)
{
	RefreshFromAssembly(); // the focus part only changes on a grab, so restored parts never take the SnapStatus
}

void UAnatomyGuideViewModel::HandlePartGrabbed(AAnatomyPartActor* Part, int32 PartIndex)
{
	FocusPart = Part;
	RefreshFromAssembly();
}

void UAnatomyGuideViewModel::HandleCompleted(const FAnatomyAssemblyResults& Results)
{
	RefreshFromAssembly();
}

void UAnatomyGuideViewModel::HandleAssemblyStateChanged()
{
	RefreshFromAssembly();
}

// ---- Commands ----

void UAnatomyGuideViewModel::HandlePrimary()
{
	if (!bShowingResults)
	{
		return;
	}
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(Assembly.Get()))
	{
		Training->ReturnToHub();
	}
}

void UAnatomyGuideViewModel::HandleSecondary()
{
	AAnatomyAssemblyActor* A = Assembly.Get();
	if (!A)
	{
		return;
	}
	if (bShowingResults)
	{
		FocusPart.Reset();
		A->Rebuild(); // explicit restart: also clears saved progress
	}
	else if (Mode == EMedXRTrainingMode::Practice)
	{
		A->ShowHint();
	}
}

// ---- Model -> view state ----

void UAnatomyGuideViewModel::RefreshFromAssembly()
{
	const AAnatomyAssemblyActor* A = Assembly.Get();
	if (!A)
	{
		UpdatePolling(false);
		return;
	}

	FAnatomyGuideInput In;
	const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(A);
	const UMedXRModuleDef* Module = Training ? Training->GetCurrentModule() : nullptr;
	In.ModuleName = Module ? Module->DisplayName : (A->Definition ? A->Definition->DisplayName : FText::GetEmpty());
	In.Mode = A->GetTrainingMode();
	In.PartCount = A->GetPartCount();
	In.PlacedCount = A->GetPlacedCount();
	In.bHintActive = A->IsHintActive();
	In.bComplete = A->IsComplete();
	In.Results = A->GetResults();

	const AAnatomyPartActor* Focus = FocusPart.Get();
	if (Focus)
	{
		In.bHasFocus = true;
		In.FocusState = A->GetPartSnapState(Focus);
		In.FocusLabel = Focus->GetLabel();
		In.FocusDistanceCm = A->GetPartDistanceToTarget(Focus);
	}

	if (Focus && In.FocusState != EAnatomySnapState::Placed)
	{
		In.NextLabel = In.FocusLabel;
	}
	else if (A->Definition)
	{
		for (int32 i = 0; i < A->Definition->Parts.Num(); ++i)
		{
			const AAnatomyPartActor* P = A->GetPart(i);
			if (P && A->GetPartSnapState(P) != EAnatomySnapState::Placed)
			{
				In.NextLabel = P->GetLabel();
				break;
			}
		}
	}

	Apply(In);
	UpdatePolling(In.bHasFocus && !In.bComplete && In.Mode != EMedXRTrainingMode::Assess
		&& (In.FocusState == EAnatomySnapState::Held || In.FocusState == EAnatomySnapState::Near));
}

void UAnatomyGuideViewModel::Apply(const FAnatomyGuideInput& In)
{
	Mode = In.Mode;
	bShowingResults = In.bComplete;
	const int32 Total = FMath::Max(1, In.PartCount);

	SetbVisible(true);
	Step->SetModuleName(In.ModuleName);
	Step->SetTotal(Total);
	Step->SetbShowProgress(true);
	Step->SetbPrimaryEnabled(true);

	if (In.bComplete)
	{
		const FAnatomyAssemblyResults& R = In.Results;
		Step->SetStep(Total);
		Step->SetTitle(LOCTEXT("CompleteTitle", "Assembly complete"));
		Step->SetBody(FText::Format(LOCTEXT("CompleteBody", "Time {0} · Misses {1} · {2} mode"),
			FormatElapsed(R.ElapsedSeconds), FText::AsNumber(R.Misses), UMedXRHubViewModel::ModeLabel(R.Mode)));
		Step->SetPrimaryLabel(LOCTEXT("ReturnToHub", "Return to hub"));
		Step->SetSecondaryLabel(LOCTEXT("Restart", "Restart"));
		Snap->SetbVisible(false);
		return;
	}

	Step->SetStep(FMath::Clamp(In.PlacedCount + 1, 1, Total));
	Step->SetTitle(In.NextLabel.IsEmpty()
		? LOCTEXT("PlaceNext", "Place the next part")
		: FText::Format(LOCTEXT("PlacePart", "Place the {0}"), In.NextLabel));
	Step->SetPrimaryLabel(FText::GetEmpty());

	switch (In.Mode)
	{
	case EMedXRTrainingMode::Learn:
		Step->SetBody(LOCTEXT("LearnBody", "Pick it up from the tray and match it to its outline. It snaps in when it lines up."));
		Step->SetSecondaryLabel(FText::GetEmpty());
		break;
	case EMedXRTrainingMode::Practice:
		Step->SetBody(In.bHintActive
			? LOCTEXT("HintBody", "The outline shows where it goes. Match it, and it snaps in when it lines up.")
			: FText::GetEmpty());
		Step->SetSecondaryLabel(LOCTEXT("Hint", "Hint"));
		break;
	case EMedXRTrainingMode::Assess:
		Step->SetBody(FText::GetEmpty());
		Step->SetSecondaryLabel(FText::GetEmpty());
		break;
	}

	const bool bShowSnap = In.bHasFocus && In.FocusState != EAnatomySnapState::Ghost;
	Snap->SetbVisible(bShowSnap);
	if (bShowSnap)
	{
		const bool bAssess = In.Mode == EMedXRTrainingMode::Assess;
		const EAnatomySnapState Shown = bAssess && In.FocusState == EAnatomySnapState::Near ? EAnatomySnapState::Held : In.FocusState;
		Snap->SetState(MapSnapState(Shown));
		Snap->SetPartLabel(In.FocusLabel);
		Snap->SetHint(bAssess ? FText::GetEmpty() : FormatSnapHint(Shown, In.FocusDistanceCm));
	}
}

void UAnatomyGuideViewModel::UpdatePolling(bool bNeeded)
{
	UWorld* World = Assembly.IsValid() ? Assembly->GetWorld() : nullptr;
	if (!World)
	{
		PollTimer.Invalidate();
		return;
	}
	FTimerManager& Timers = World->GetTimerManager();
	if (bNeeded && !Timers.IsTimerActive(PollTimer))
	{
		Timers.SetTimer(PollTimer, this, &UAnatomyGuideViewModel::RefreshFromAssembly, AnatomyGuide::PollSeconds, true);
	}
	else if (!bNeeded && PollTimer.IsValid())
	{
		Timers.ClearTimer(PollTimer);
	}
}

// ---- Pure mapping ----

EMedXRSnapState UAnatomyGuideViewModel::MapSnapState(EAnatomySnapState State)
{
	switch (State)
	{
	case EAnatomySnapState::Ghost:  return EMedXRSnapState::Ghost;
	case EAnatomySnapState::Held:   return EMedXRSnapState::Held;
	case EAnatomySnapState::Near:   return EMedXRSnapState::Near;
	case EAnatomySnapState::Placed: return EMedXRSnapState::Placed;
	case EAnatomySnapState::Wrong:  return EMedXRSnapState::Wrong;
	}
	return EMedXRSnapState::Ghost;
}

FText UAnatomyGuideViewModel::FormatSnapHint(EAnatomySnapState State, float DistanceCm)
{
	switch (State)
	{
	case EAnatomySnapState::Held:
	case EAnatomySnapState::Near:
		if (DistanceCm >= 0.f)
		{
			FNumberFormattingOptions Whole;
			Whole.MaximumFractionalDigits = 0;
			return FText::Format(LOCTEXT("CmFromTarget", "{0} cm from target"), FText::AsNumber(FMath::RoundToInt(DistanceCm), &Whole));
		}
		return FText::GetEmpty();
	case EAnatomySnapState::Wrong:
		return LOCTEXT("WrongHint", "Not quite. Check the angle and try again.");
	default:
		return FText::GetEmpty();
	}
}

FText UAnatomyGuideViewModel::FormatElapsed(float Seconds)
{
	const int32 Total = FMath::Max(0, FMath::RoundToInt(Seconds));
	return FText::FromString(FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60));
}

#undef LOCTEXT_NAMESPACE
