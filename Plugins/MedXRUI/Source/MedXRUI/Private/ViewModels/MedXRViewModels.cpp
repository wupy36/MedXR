#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "MedXRSettings.h"
#include "MedXRUI.h"
#include "Training/MedXRModuleDef.h"
#include "Training/MedXRTrainingSubsystem.h"
#include "ViewModels/MedXRComponentViewModels.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "ViewModels/MedXRViewModel.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

// ---------------------------------------------------------------------------------------------------------------
UWorld* UMedXRViewModel::GetWorld() const
{
	if (const UObject* Context = WorldContext.Get())
	{
		return Context->GetWorld();
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
UMedXRGuideViewModel::UMedXRGuideViewModel()
{
	Step = CreateDefaultSubobject<UMedXRStepViewModel>(TEXT("Step"));
	Snap = CreateDefaultSubobject<UMedXRSnapViewModel>(TEXT("Snap"));
}

// ---------------------------------------------------------------------------------------------------------------
void UMedXRModuleCardViewModel::SetFromModule(UMedXRModuleDef* InModule, const FMedXRModuleProgress& Progress)
{
	Module = InModule;
	if (!InModule)
	{
		return;
	}
	SetTitle(InModule->DisplayName);
	SetDescription(InModule->Description);
	SetMinutes(InModule->EstMinutes);
	SetStepCount(InModule->StepCount);
	// Completed keeps StepsDone == StepCount so the bars read full; HasProgress() stays false (Start, not Resume).
	SetbCompleted(Progress.bCompleted);
	SetStepsDone(Progress.bCompleted ? InModule->StepCount : FMath::Clamp(Progress.StepsDone, 0, InModule->StepCount));
	SetArt(InModule->Art);
	SetbLocked(InModule->bLocked);
}

// ---------------------------------------------------------------------------------------------------------------
FText UMedXRHubViewModel::ModeLabel(EMedXRTrainingMode InMode)
{
	switch (InMode)
	{
	case EMedXRTrainingMode::Learn:    return LOCTEXT("ModeLearn", "Learn");
	case EMedXRTrainingMode::Practice: return LOCTEXT("ModePractice", "Practice");
	case EMedXRTrainingMode::Assess:   return LOCTEXT("ModeAssess", "Assess");
	}
	return FText::GetEmpty();
}

FText UMedXRHubViewModel::ModeHint(EMedXRTrainingMode InMode)
{
	switch (InMode)
	{
	case EMedXRTrainingMode::Learn:    return LOCTEXT("HintLearn", "Guided, hints on");
	case EMedXRTrainingMode::Practice: return LOCTEXT("HintPractice", "Hints on request");
	case EMedXRTrainingMode::Assess:   return LOCTEXT("HintAssess", "Scored, no hints");
	}
	return FText::GetEmpty();
}

void UMedXRHubViewModel::InitializeViewModel(UObject* Context)
{
	Super::InitializeViewModel(Context);

	SetTitle(LOCTEXT("HubTitle", "Med XR Open Suite"));
	SetSubtitle(LOCTEXT("HubSubtitle", "Choose a module to begin."));
	SetFooterHint(LOCTEXT("HubFooter", "Point at a module and pull the trigger, or reach out and press it."));

	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(Context))
	{
		SetUserName(FText::FromString(Training->GetUserName()));
		SetMode(Training->GetMode());
		ProgressHandle = Training->OnProgressChanged.AddUObject(this, &UMedXRHubViewModel::RefreshProgress);
	}
	else
	{
		SetUserName(LOCTEXT("DefaultUser", "Learner"));
	}

	// Load every module definition (they are tiny) and build the cards.
	UAssetManager* AM = UAssetManager::GetIfInitialized();
	if (!AM)
	{
		return;
	}
	TArray<FPrimaryAssetId> Ids;
	AM->GetPrimaryAssetIdList(UMedXRModuleDef::PrimaryAssetType, Ids);
	if (Ids.Num() == 0)
	{
		UE_LOG(LogMedXRUI, Warning, TEXT("Hub: no MedXRModule assets found. Run Content/Python/medxr_ui_assets.py."));
		return;
	}
	SetbLoading(true);
	AM->LoadPrimaryAssets(Ids, {}, FStreamableDelegate::CreateWeakLambda(this, [this, Ids]()
	{
		TArray<UMedXRModuleDef*> Defs;
		if (UAssetManager* Manager = UAssetManager::GetIfInitialized())
		{
			for (const FPrimaryAssetId& Id : Ids)
			{
				if (UMedXRModuleDef* Def = Manager->GetPrimaryAssetObject<UMedXRModuleDef>(Id))
				{
					Defs.Add(Def);
				}
			}
		}
		SetModules(Defs);
		SetbLoading(false);
	}));
}

void UMedXRHubViewModel::DeinitializeViewModel()
{
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get()))
	{
		Training->OnProgressChanged.Remove(ProgressHandle);
	}
	Super::DeinitializeViewModel();
}

void UMedXRHubViewModel::SetModules(const TArray<UMedXRModuleDef*>& Modules)
{
	TArray<UMedXRModuleDef*> Sorted = Modules;
	Sorted.RemoveAll([](const UMedXRModuleDef* D) { return D == nullptr; });
	Sorted.Sort([](const UMedXRModuleDef& A, const UMedXRModuleDef& B) { return A.SortOrder < B.SortOrder; });

	const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get());

	TArray<TObjectPtr<UMedXRModuleCardViewModel>> NewCards;
	for (UMedXRModuleDef* Def : Sorted)
	{
		UMedXRModuleCardViewModel* Card = NewObject<UMedXRModuleCardViewModel>(this);
		Card->InitializeViewModel(WorldContext.Get());
		Card->SetFromModule(Def, Training ? Training->GetProgress(Def) : FMedXRModuleProgress());
		Card->OnSelectRequested.AddUObject(this, &UMedXRHubViewModel::HandleSelect);
		Card->OnStartRequested.AddUObject(this, &UMedXRHubViewModel::HandleStart);
		Card->OnRestartRequested.AddUObject(this, &UMedXRHubViewModel::HandleRestart);
		NewCards.Add(Card);
	}
	Cards = MoveTemp(NewCards);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Cards);
}

void UMedXRHubViewModel::RefreshProgress()
{
	const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get());
	if (!Training)
	{
		return;
	}
	for (UMedXRModuleCardViewModel* Card : Cards)
	{
		Card->SetFromModule(Card->GetModule(), Training->GetProgress(Card->GetModule()));
	}
}

void UMedXRHubViewModel::SelectMode(EMedXRTrainingMode InMode)
{
	SetMode(InMode);
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get()))
	{
		Training->SetMode(InMode);
	}
}

UMedXRModuleCardViewModel* UMedXRHubViewModel::GetSelectedCard() const
{
	for (UMedXRModuleCardViewModel* Card : Cards)
	{
		if (Card->GetbSelected())
		{
			return Card;
		}
	}
	return nullptr;
}

void UMedXRHubViewModel::HandleSelect(UMedXRModuleCardViewModel* Card)
{
	if (!Card || Card->GetbLocked())
	{
		return;
	}
	// Only one card is selected at a time.
	for (UMedXRModuleCardViewModel* Other : Cards)
	{
		Other->SetbSelected(Other == Card);
	}
}

void UMedXRHubViewModel::HandleStart(UMedXRModuleCardViewModel* Card)
{
	StartCard(Card, false);
}

void UMedXRHubViewModel::HandleRestart(UMedXRModuleCardViewModel* Card)
{
	StartCard(Card, true);
}

void UMedXRHubViewModel::StartCard(UMedXRModuleCardViewModel* Card, bool bRestart)
{
	// Start only works on the selected card: the second, deliberate press.
	if (!Card || !Card->GetbSelected() || Card->GetbLocked())
	{
		return;
	}
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get()))
	{
		Training->SetMode(Mode);
		Training->StartModule(Card->GetModule(), bRestart);
	}
}

// ---------------------------------------------------------------------------------------------------------------
void UMedXRSettingsViewModel::InitializeViewModel(UObject* Context)
{
	Super::InitializeViewModel(Context);
	if (const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(Context))
	{
		const FMedXRComfortSettings& C = Training->GetComfort();
		SetbSeated(C.bSeated);
		SetbSnapTurn(C.bSnapTurn);
		SetbLeftHanded(C.bLeftHanded);
		SetHaptics(C.Haptics);
	}
}

void UMedXRSettingsViewModel::ChooseSeated(bool bIn)                  { SetbSeated(bIn); Push(); }
void UMedXRSettingsViewModel::ChooseSnapTurn(bool bIn)                { SetbSnapTurn(bIn); Push(); }
void UMedXRSettingsViewModel::ChooseLeftHanded(bool bIn)              { SetbLeftHanded(bIn); Push(); }
void UMedXRSettingsViewModel::ChooseHaptics(EMedXRHapticStrength In) { SetHaptics(In); Push(); }

void UMedXRSettingsViewModel::Push()
{
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(WorldContext.Get()))
	{
		FMedXRComfortSettings C;
		C.bSeated = bSeated;
		C.bSnapTurn = bSnapTurn;
		C.bLeftHanded = bLeftHanded;
		C.Haptics = Haptics;
		Training->SetComfort(C);
	}
}

// ---------------------------------------------------------------------------------------------------------------
void UMedXRPauseViewModel::InitializeViewModel(UObject* InContext)
{
	Super::InitializeViewModel(InContext);
	const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(InContext);
	const UMedXRModuleDef* Module = Training ? Training->GetCurrentModule() : nullptr;
	const FText ModeText = UMedXRHubViewModel::ModeLabel(Training ? Training->GetMode() : EMedXRTrainingMode::Learn);
	SetContext(Module
		? FText::Format(LOCTEXT("PauseContext", "{0} · {1}"), Module->DisplayName, ModeText)
		: ModeText);

	// In the hub there is nothing to restart and nowhere to return to.
	bool bHub = Module == nullptr;
	if (const UWorld* World = GetWorld())
	{
		const FString MapPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
		bHub |= MapPackage == GetDefault<UMedXRSettings>()->HubLevel.GetLongPackageName();
	}
	SetbInHub(bHub);
}

UMedXRSettingsViewModel* UMedXRPauseViewModel::OpenSettings()
{
	if (SettingsViewModel)
	{
		SettingsViewModel->DeinitializeViewModel();
	}
	SettingsViewModel = NewObject<UMedXRSettingsViewModel>(this);
	SettingsViewModel->InitializeViewModel(WorldContext.Get());
	OnSettingsOpened.Broadcast();
	return SettingsViewModel;
}

void UMedXRPauseViewModel::DeinitializeViewModel()
{
	if (SettingsViewModel)
	{
		SettingsViewModel->DeinitializeViewModel();
		SettingsViewModel = nullptr;
	}
	Super::DeinitializeViewModel();
}

#undef LOCTEXT_NAMESPACE
