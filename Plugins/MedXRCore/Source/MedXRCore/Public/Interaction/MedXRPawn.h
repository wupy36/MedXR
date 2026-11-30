#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Input/MedXRInputSource.h"
#include "Training/MedXRTrainingTypes.h"
#include "MedXRPawn.generated.h"

class UCameraComponent;
class FMedXRControllerInputSource;
class UMotionControllerComponent;
class UMedXRInteractorComponent;
class UMedXRPokeButtonComponent;
class UStaticMeshComponent;
class USkinnedMeshComponent;
class UTextRenderComponent;
class UInputMappingContext;
class UWidgetInteractionComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMedXRReturnToHub);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMedXRMenuRequested);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMedXRWristToggle, bool, bOn);

/**
 * Standing XR pawn: tracking origin, HMD camera, two interactors and a wrist menu on the left hand.
 * Owns: the input sources (controller + hand tracking) and their lifetime.
 * Must not: contain station logic. Stations listen to the wrist delegates if they care.
 * Threading: game thread.
 */
UCLASS()
class MEDXRCORE_API AMedXRPawn : public APawn
{
	GENERATED_BODY()

public:
	AMedXRPawn();

	UPROPERTY(BlueprintAssignable, Category = "MedXR")
	FOnMedXRReturnToHub OnReturnToHubRequested;

	/** Wrist Menu button. The game mode opens the pause panel. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR")
	FOnMedXRMenuRequested OnMenuRequested;

	UFUNCTION(BlueprintCallable, Category = "MedXR")
	void RequestReturnToHub() { OnReturnToHubRequested.Broadcast(); }

	/** Current state of the wrist Guides toggle. */
	UFUNCTION(BlueprintPure, Category = "MedXR")
	bool AreGuidesOn() const;

	/** Sets the Guides toggle (e.g. from the pause panel) and notifies stations. */
	UFUNCTION(BlueprintCallable, Category = "MedXR")
	void SetGuidesOn(bool bOn);

	/** Seated height offset and which wrist carries the menu. Called on BeginPlay and whenever settings change. */
	void ApplyComfort(const FMedXRComfortSettings& Comfort);

	/** Camera (HMD) transform, for placing panels in front of the learner. */
	UFUNCTION(BlueprintPure, Category = "MedXR")
	FTransform GetViewTransform() const;

	/** Generic wrist toggle (stations decide its meaning, e.g. ghost targets on/off). */
	UPROPERTY(BlueprintAssignable, Category = "MedXR")
	FOnMedXRWristToggle OnWristToggleChanged;

	UFUNCTION(BlueprintPure, Category = "MedXR")
	UMedXRInteractorComponent* GetInteractor(EControllerHand Hand) const;

	/** Eye height used when no HMD is present (desktop debugging). */
	UPROPERTY(EditAnywhere, Category = "MedXR", meta = (Units = "cm"))
	float DesktopEyeHeightCm = 165.f;

	/** Desktop camera pitch at BeginPlay, so trays and front panels at waist height are in frame. */
	UPROPERTY(EditAnywhere, Category = "MedXR", meta = (Units = "deg", ClampMin = "-70", ClampMax = "70"))
	float DesktopDefaultPitchDeg = -15.f;

	/** Desktop look pitch limit, up and down. */
	UPROPERTY(EditAnywhere, Category = "MedXR", meta = (Units = "deg", ClampMin = "0", ClampMax = "89"))
	float DesktopMaxPitchDeg = 70.f;

	/**
	 * Desktop (no HMD) only: turns the camera by these degrees (pitch clamped to +-DesktopMaxPitchDeg).
	 * Does nothing while an HMD is enabled: the headset owns the camera then.
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR")
	void AddDesktopLook(float YawDeg, float PitchDeg);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Desktop camera rotation relative to the VR origin (yaw and pitch only). */
	FRotator DesktopLook = FRotator::ZeroRotator;

protected:

private:
	void CreateInputSources();

	UFUNCTION()
	void HandleMenuPressed(UMedXRPokeButtonComponent* Button);

	UFUNCTION()
	void HandleTogglePressed(UMedXRPokeButtonComponent* Button);

	/** Shows the controller model for controller input and the placeholder sphere otherwise. */
	UFUNCTION()
	void HandleInputSourceChanged(UMedXRInteractorComponent* Interactor, FName NewSource);

	void HandleGrabPressed(UMedXRInteractorComponent* Interactor);

	/** Menu open or close cue, chosen by whether the game is paused (the menu pauses it). */
	void PlayMenuCue() const;
	void RefreshHandVisuals(UMedXRInteractorComponent* Interactor);

	/**
	 * Adds Meta's tracked hand mesh (OculusXRHandComponent) to each grip motion controller, if the Meta XR plugin is
	 * loaded. Found by class path and configured by reflection, so this module does not link a vendor SDK.
	 */
	void CreateTrackedHandMeshes();

	/** Places a Meta hand mesh on the tracked hand by fitting its palm bones to the tracked palm joints. */
	void FitTrackedHandMesh(USkinnedMeshComponent* Mesh, EControllerHand Hand);

	/** Meta hand meshes; null when the plugin is absent. Owned by this actor (instance components). */
	TWeakObjectPtr<USkinnedMeshComponent> LeftHandMesh;
	TWeakObjectPtr<USkinnedMeshComponent> RightHandMesh;
	/** Whether each hand mesh had its runtime skeletal mesh at the last refresh (it loads after the XR session starts). */
	bool bLeftHandMeshReady = false;
	bool bRightHandMeshReady = false;

	bool bLeftHintDone = false;
	bool bRightHintDone = false;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<USceneComponent> VROrigin;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRInteractorComponent> LeftInteractor;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRInteractorComponent> RightInteractor;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> LeftVisual;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> RightVisual;

	/** Grip-pose motion controllers that carry the controller models (late-updated on the render thread). */
	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMotionControllerComponent> LeftGrip;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMotionControllerComponent> RightGrip;

	/** Meta Quest Touch Plus models, shown while that hand is driven by a controller. */
	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> LeftController;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> RightController;

	/** "Trigger" hint above each controller until that hand first presses the trigger. */
	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UTextRenderComponent> LeftHint;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UTextRenderComponent> RightHint;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<USceneComponent> WristMenu;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI")
	TObjectPtr<UWidgetInteractionComponent> LeftPointer;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI")
	TObjectPtr<UWidgetInteractionComponent> RightPointer;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI")
	TObjectPtr<UStaticMeshComponent> LeftRay;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI")
	TObjectPtr<UStaticMeshComponent> RightRay;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UMedXRPokeButtonComponent> MenuButton;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UMedXRPokeButtonComponent> ToggleButton;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UTextRenderComponent> MenuLabel;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UTextRenderComponent> ToggleLabel;

	/** Keeps the loaded Enhanced Input assets alive. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedInputAssets;

	FDelegateHandle ComfortHandle;
	float StandingOriginZ = 0.f;

	TUniquePtr<IMedXRInputSource> ControllerSource;
	/** Typed view of ControllerSource, for reading the menu buttons. */
	FMedXRControllerInputSource* ControllerInput = nullptr;
	bool bMenuKeyDown = false;
	TUniquePtr<IMedXRInputSource> HandSource;
};
