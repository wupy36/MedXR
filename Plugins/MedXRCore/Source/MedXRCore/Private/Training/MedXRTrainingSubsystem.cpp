#include "Training/MedXRTrainingSubsystem.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "TimerManager.h"
#include "Training/MedXRModuleDef.h"

namespace MedXRTraining
{
	const TCHAR* SlotName = TEXT("MedXRProgress");
	constexpr int32 UserIndex = 0;
}

UMedXRTrainingSubsystem* UMedXRTrainingSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UMedXRTrainingSubsystem>() : nullptr;
}

void UMedXRTrainingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(MedXRTraining::SlotName, MedXRTraining::UserIndex))
	{
		if (const UMedXRProgressSave* Saved = Cast<UMedXRProgressSave>(UGameplayStatics::LoadGameFromSlot(MedXRTraining::SlotName, MedXRTraining::UserIndex)))
		{
			Progress = Saved->Modules;
			Comfort = Saved->Comfort;
			Mode = Saved->LastMode;
			if (!Saved->UserName.IsEmpty())
			{
				UserName = Saved->UserName;
			}
		}
	}
}

void UMedXRTrainingSubsystem::Save() const
{
	UMedXRProgressSave* SaveObj = Cast<UMedXRProgressSave>(UGameplayStatics::CreateSaveGameObject(UMedXRProgressSave::StaticClass()));
	SaveObj->Modules = Progress;
	SaveObj->Comfort = Comfort;
	SaveObj->LastMode = Mode;
	SaveObj->UserName = UserName;
	UGameplayStatics::AsyncSaveGameToSlot(SaveObj, MedXRTraining::SlotName, MedXRTraining::UserIndex);
}

void UMedXRTrainingSubsystem::SetMode(EMedXRTrainingMode InMode)
{
	if (Mode != InMode)
	{
		Mode = InMode;
		Save();
		OnModeChanged.Broadcast(Mode);
		OnModeChangedDynamic.Broadcast(Mode);
	}
}

FName UMedXRTrainingSubsystem::ModuleKey(const UMedXRModuleDef* Module)
{
	return Module ? Module->GetFName() : NAME_None;
}

FMedXRModuleProgress UMedXRTrainingSubsystem::GetProgress(const UMedXRModuleDef* Module) const
{
	const FMedXRModuleProgress* P = Progress.Find(ModuleKey(Module));
	return P ? *P : FMedXRModuleProgress();
}

FMedXRModuleProgress* UMedXRTrainingSubsystem::CurrentProgress()
{
	return CurrentModule ? &Progress.FindOrAdd(ModuleKey(CurrentModule)) : nullptr;
}

void UMedXRTrainingSubsystem::RecordStepsDone(int32 StepsDone)
{
	if (FMedXRModuleProgress* P = CurrentProgress())
	{
		if (StepsDone > P->StepsDone)
		{
			P->StepsDone = StepsDone;
			Save();
			OnProgressChanged.Broadcast();
		}
	}
}

void UMedXRTrainingSubsystem::RecordPlacedPart(int32 PartIndex)
{
	if (FMedXRModuleProgress* P = CurrentProgress())
	{
		if (!P->PlacedParts.Contains(PartIndex))
		{
			P->PlacedParts.Add(PartIndex);
			P->StepsDone = FMath::Max(P->StepsDone, P->PlacedParts.Num());
			Save();
			OnProgressChanged.Broadcast();
		}
	}
}

void UMedXRTrainingSubsystem::RecordCompleted()
{
	if (FMedXRModuleProgress* P = CurrentProgress())
	{
		P->bCompleted = true;
		if (CurrentModule)
		{
			P->StepsDone = FMath::Max(P->StepsDone, CurrentModule->StepCount);
		}
		Save();
		OnProgressChanged.Broadcast();
	}
}

void UMedXRTrainingSubsystem::ClearCurrentModuleProgress()
{
	bResuming = false;
	if (CurrentModule)
	{
		Progress.Add(ModuleKey(CurrentModule), FMedXRModuleProgress());
		Save();
		OnProgressChanged.Broadcast();
	}
}

void UMedXRTrainingSubsystem::SetComfort(const FMedXRComfortSettings& InComfort)
{
	if (!(Comfort == InComfort))
	{
		Comfort = InComfort;
		Save();
		OnComfortChanged.Broadcast(Comfort);
	}
}

void UMedXRTrainingSubsystem::StartModule(UMedXRModuleDef* Module, bool bRestart)
{
	if (!Module || Module->bLocked || Module->Level.IsNull())
	{
		UE_LOG(LogMedXRCore, Warning, TEXT("StartModule: %s cannot be started"), *GetNameSafe(Module));
		return;
	}

	CurrentModule = Module;
	const FMedXRModuleProgress Existing = GetProgress(Module);
	bResuming = !bRestart && Existing.StepsDone > 0 && !Existing.bCompleted;
	if (!bResuming)
	{
		Progress.Add(ModuleKey(Module), FMedXRModuleProgress());
	}
	Save();
	OnProgressChanged.Broadcast();

	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("ModuleStart"), Module->DisplayName.ToString(), *StaticEnum<EMedXRTrainingMode>()->GetNameStringByValue((int64)Mode), bResuming ? 1.f : 0.f);
	}
	TravelTo(Module->Level);
}

void UMedXRTrainingSubsystem::RestartCurrentModule()
{
	if (CurrentModule)
	{
		StartModule(CurrentModule, true);
		return;
	}
	// Level opened directly (editor): just reload it.
	if (const UWorld* World = GetWorld())
	{
		bResuming = false;
		TravelTo(TSoftObjectPtr<UWorld>(FSoftObjectPath(World->GetPathName())));
	}
}

void UMedXRTrainingSubsystem::ReturnToHub()
{
	CurrentModule = nullptr;
	bResuming = false;
	TravelTo(GetDefault<UMedXRSettings>()->HubLevel);
}

void UMedXRTrainingSubsystem::TravelTo(const TSoftObjectPtr<UWorld>& Level)
{
	UWorld* World = GetWorld();
	if (!World || bTravelling || Level.IsNull())
	{
		return;
	}
	bTravelling = true;

	UGameplayStatics::SetGamePaused(World, false);
	UMedXRAudioSubsystem::Play(World, MedXRCue::FadeWhoosh);

	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0))
	{
		Cam->StartCameraFade(0.f, 1.f, Settings->FadeSeconds, Settings->FadeColor, false, true);
	}

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Level]()
	{
		bTravelling = false;
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, Level);
	}), FMath::Max(Settings->FadeSeconds, 0.01f), false);
}

void UMedXRTrainingSubsystem::FadeIn(const UObject* WorldContext) const
{
	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
	{
		Cam->StartCameraFade(1.f, 0.f, Settings->FadeSeconds, Settings->FadeColor, false, false);
	}
}
