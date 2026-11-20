#pragma once

#include "CoreMinimal.h"
#include "Training/MedXRTrainingTypes.h"
#include "ViewModels/MedXRViewModel.h"
#include "MedXRHubViewModels.generated.h"

class UMedXRModuleDef;
class UMedXRModuleCardViewModel;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMedXRCardRequest, UMedXRModuleCardViewModel*);

/** One module card on the hub. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRModuleCardViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Description)
	MEDXR_VM_FIELD(int32, Minutes)
	MEDXR_VM_FIELD(int32, StepsDone)
	MEDXR_VM_FIELD(int32, StepCount)
	MEDXR_VM_FIELD(EMedXRModuleArt, Art)
	MEDXR_VM_FIELD(bool, bLocked)
	MEDXR_VM_FIELD(bool, bSelected)
	MEDXR_VM_FIELD(bool, bCompleted)

public:
	/** Fills the card from a module definition and its saved progress. */
	void SetFromModule(UMedXRModuleDef* InModule, const FMedXRModuleProgress& Progress);

	UMedXRModuleDef* GetModule() const { return Module; }

	/** Has unfinished progress: shows Resume + Restart instead of Start. */
	UFUNCTION(BlueprintPure, Category = "MedXR|Hub")
	bool HasProgress() const { return StepsDone > 0 && StepsDone < StepCount; }

	// Commands (the hub viewmodel listens).
	UFUNCTION(BlueprintCallable, Category = "MedXR|Hub") void RequestSelect() { OnSelectRequested.Broadcast(this); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Hub") void RequestStart() { OnStartRequested.Broadcast(this); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Hub") void RequestRestart() { OnRestartRequested.Broadcast(this); }

	FOnMedXRCardRequest OnSelectRequested;
	FOnMedXRCardRequest OnStartRequested;
	FOnMedXRCardRequest OnRestartRequested;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMedXRModuleDef> Module;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText Title;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText Description;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	int32 Minutes = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	int32 StepsDone = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	int32 StepCount = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	EMedXRModuleArt Art = EMedXRModuleArt::None;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	bool bLocked = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	bool bSelected = false;

	/** Finished at least once: StepsDone == StepCount, meta reads "Completed". */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	bool bCompleted = false;
};

/**
 * The hub (MainMenu): mode switch and module cards.
 * Selecting a card never launches it; Start on the selected card does (a stray trigger pull cannot drop
 * someone into a scene). Modules come from the Asset Manager (type MedXRModule), so a new module is a new asset.
 */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRHubViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Title)
	MEDXR_VM_FIELD(FText, Subtitle)
	MEDXR_VM_FIELD(FText, UserName)
	MEDXR_VM_FIELD(EMedXRTrainingMode, Mode)
	MEDXR_VM_FIELD(FText, FooterHint)
	MEDXR_VM_FIELD(bool, bLoading)

public:
	virtual void InitializeViewModel(UObject* Context) override;
	virtual void DeinitializeViewModel() override;

	const TArray<TObjectPtr<UMedXRModuleCardViewModel>>& GetCards() const { return Cards; }

	UFUNCTION(BlueprintCallable, Category = "MedXR|Hub")
	void SelectMode(EMedXRTrainingMode InMode);

	/** Adds cards directly (tests, or a hub that does not use the Asset Manager). */
	void SetModules(const TArray<UMedXRModuleDef*>& Modules);

	UMedXRModuleCardViewModel* GetSelectedCard() const;

	/** Mode label and one-line hint for the segmented control. */
	static FText ModeLabel(EMedXRTrainingMode InMode);
	static FText ModeHint(EMedXRTrainingMode InMode);

private:
	void HandleSelect(UMedXRModuleCardViewModel* Card);
	void HandleStart(UMedXRModuleCardViewModel* Card);
	void HandleRestart(UMedXRModuleCardViewModel* Card);
	void RefreshProgress();
	void StartCard(UMedXRModuleCardViewModel* Card, bool bRestart);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText Title;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText Subtitle;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText UserName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UMedXRModuleCardViewModel>> Cards;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	FText FooterHint;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Hub", meta = (AllowPrivateAccess = "true"))
	bool bLoading = false;

	FDelegateHandle ProgressHandle;
};

/** Comfort settings (hub > gear). Writes through to UMedXRTrainingSubsystem, which saves. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRSettingsViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(bool, bSeated)
	MEDXR_VM_FIELD(bool, bSnapTurn)
	MEDXR_VM_FIELD(bool, bLeftHanded)
	MEDXR_VM_FIELD(EMedXRHapticStrength, Haptics)

public:
	virtual void InitializeViewModel(UObject* Context) override;

	UFUNCTION(BlueprintCallable, Category = "MedXR|Settings") void ChooseSeated(bool bIn);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Settings") void ChooseSnapTurn(bool bIn);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Settings") void ChooseLeftHanded(bool bIn);
	UFUNCTION(BlueprintCallable, Category = "MedXR|Settings") void ChooseHaptics(EMedXRHapticStrength In);

private:
	void Push();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Settings", meta = (AllowPrivateAccess = "true"))
	bool bSeated = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Settings", meta = (AllowPrivateAccess = "true"))
	bool bSnapTurn = true;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Settings", meta = (AllowPrivateAccess = "true"))
	bool bLeftHanded = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Settings", meta = (AllowPrivateAccess = "true"))
	EMedXRHapticStrength Haptics = EMedXRHapticStrength::Medium;
};

/** Pause panel opened from the wrist Menu button. The game mode binds the commands. */
UCLASS(BlueprintType)
class MEDXRUI_API UMedXRPauseViewModel : public UMedXRViewModel
{
	GENERATED_BODY()

	MEDXR_VM_FIELD(FText, Context)
	MEDXR_VM_FIELD(bool, bInHub)
	MEDXR_VM_FIELD(bool, bGuidesOn)

public:
	virtual void InitializeViewModel(UObject* InContext) override;

	UFUNCTION(BlueprintCallable, Category = "MedXR|Pause") void Resume() { OnResume.Broadcast(); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Pause") void Restart() { OnRestart.Broadcast(); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Pause") void ReturnToHub() { OnReturnToHub.Broadcast(); }
	UFUNCTION(BlueprintCallable, Category = "MedXR|Pause") void ToggleGuides() { SetbGuidesOn(!bGuidesOn); OnGuidesChanged.Broadcast(); }

	/**
	 * Settings from the pause menu: returns a fresh settings viewmodel on the same persisted comfort settings as the
	 * hub's (it reads and writes the training subsystem, so changes apply live). The previous one is deinitialised.
	 * The pause screen pushes the settings screen with it.
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Pause")
	UMedXRSettingsViewModel* OpenSettings();

	UMedXRSettingsViewModel* GetSettingsViewModel() const { return SettingsViewModel; }

	virtual void DeinitializeViewModel() override;

	FSimpleMulticastDelegate OnResume;
	FSimpleMulticastDelegate OnRestart;
	FSimpleMulticastDelegate OnReturnToHub;
	FSimpleMulticastDelegate OnGuidesChanged;
	FSimpleMulticastDelegate OnSettingsOpened;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMedXRSettingsViewModel> SettingsViewModel;

	/** "Ventilator · Learn". */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Pause", meta = (AllowPrivateAccess = "true"))
	FText Context;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Pause", meta = (AllowPrivateAccess = "true"))
	bool bInHub = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "MedXR|Pause", meta = (AllowPrivateAccess = "true"))
	bool bGuidesOn = true;
};
