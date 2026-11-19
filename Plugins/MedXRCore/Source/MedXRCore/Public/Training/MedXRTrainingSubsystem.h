#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Training/MedXRTrainingTypes.h"
#include "MedXRTrainingSubsystem.generated.h"

class UMedXRModuleDef;

/** On-disk progress: one slot per device. */
UCLASS()
class MEDXRCORE_API UMedXRProgressSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FName, FMedXRModuleProgress> Modules;

	UPROPERTY()
	FMedXRComfortSettings Comfort;

	UPROPERTY()
	EMedXRTrainingMode LastMode = EMedXRTrainingMode::Learn;

	UPROPERTY()
	FString UserName;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMedXRComfortChanged, const FMedXRComfortSettings&);
DECLARE_MULTICAST_DELEGATE(FOnMedXRProgressChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMedXRModeChanged, EMedXRTrainingMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMedXRModeChangedDynamic, EMedXRTrainingMode, NewMode);

/**
 * The training session across level changes: which module is running, in which mode, and saved progress.
 * Owns: the current module and mode, the progress save, comfort settings, and level travel with a fade.
 * Must not: know any station or UI type. Stations report steps; the hub reads progress.
 * Threading: game thread only.
 */
UCLASS()
class MEDXRCORE_API UMedXRTrainingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UMedXRTrainingSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// ---- Mode and module ----
	UFUNCTION(BlueprintPure, Category = "MedXR|Training")
	EMedXRTrainingMode GetMode() const { return Mode; }

	/** Saves; fires OnModeChanged and OnModeChangedDynamic only when the mode actually changes. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void SetMode(EMedXRTrainingMode InMode);

	FOnMedXRModeChanged OnModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Training", meta = (DisplayName = "On Mode Changed"))
	FOnMedXRModeChangedDynamic OnModeChangedDynamic;

	UFUNCTION(BlueprintPure, Category = "MedXR|Training")
	UMedXRModuleDef* GetCurrentModule() const { return CurrentModule; }

	/** True when the current module was entered with Resume: stations restore saved progress. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Training")
	bool IsResuming() const { return bResuming; }

	/** Starts a module: remembers module and mode, clears progress on restart, fades out and opens its level. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void StartModule(UMedXRModuleDef* Module, bool bRestart);

	/** Reloads the current level from the start of the module. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void RestartCurrentModule();

	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void ReturnToHub();

	/** Fade to the backdrop colour, then open the level. Unpauses first so the fade and timer run. */
	void TravelTo(const TSoftObjectPtr<UWorld>& Level);

	/** Fade in from the backdrop colour (called by the game mode when a level starts). */
	void FadeIn(const UObject* WorldContext) const;

	// ---- Progress ----
	FMedXRModuleProgress GetProgress(const UMedXRModuleDef* Module) const;

	/** Current module only. Saves immediately, so Resume survives a crash or the headset being taken off. */
	void RecordStepsDone(int32 StepsDone);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void RecordPlacedPart(int32 PartIndex);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void RecordCompleted();

	/** Current module only: forgets its saved progress (explicit in-scene restart), saves and fires OnProgressChanged. Ends Resume. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Training")
	void ClearCurrentModuleProgress();

	FOnMedXRProgressChanged OnProgressChanged;

	// ---- Comfort ----
	const FMedXRComfortSettings& GetComfort() const { return Comfort; }
	void SetComfort(const FMedXRComfortSettings& InComfort);
	FOnMedXRComfortChanged OnComfortChanged;

	const FString& GetUserName() const { return UserName; }

private:
	FMedXRModuleProgress* CurrentProgress();
	static FName ModuleKey(const UMedXRModuleDef* Module);
	void Save() const;

	UPROPERTY(Transient)
	TObjectPtr<UMedXRModuleDef> CurrentModule;

	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;
	bool bResuming = false;
	bool bTravelling = false;

	TMap<FName, FMedXRModuleProgress> Progress;
	FMedXRComfortSettings Comfort;
	FString UserName = TEXT("Learner");
};
