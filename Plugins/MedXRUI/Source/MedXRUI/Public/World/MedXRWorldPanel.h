#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MedXRWorldPanel.generated.h"

class UMedXRPanelComponent;
class UMedXRViewModel;
class UUserWidget;

/**
 * A floating MedXR panel: one widget on a UMedXRPanelComponent, driven by one viewmodel.
 *
 * Viewmodel:
 *  - BeginPlay creates a ViewModelClass instance (outer and context: this actor), calls InitializeViewModel(this) and
 *    hands it to the widget. EndPlay calls DeinitializeViewModel on it.
 *  - The widget gets it through UMedXRView/UMedXRScreen::SetViewModel. Any other UUserWidget gets it through its
 *    MVVM view (SetViewModelByClass), if it has one.
 *  - SetViewModel swaps in a viewmodel owned by someone else (a station's controller): the panel never initialises or
 *    deinitialises those. CreateViewModel swaps in a new panel-owned one. Either way an owned predecessor is deinitialised.
 *  - SetWidgetClass swaps the widget and re-applies the current viewmodel.
 *
 * Placement (all optional):
 *  - bPlaceInFrontOfPlayer: one tick after BeginPlay (so the HMD pose is tracked), PlacementDistance in front of the
 *    eyes along the level view direction, PlacementDrop below them, facing the player. PlaceInFrontOfPlayer() re-runs it
 *    (e.g. each time the pause panel opens).
 *  - bFacePlayer: turns to face the player every tick (yaw only, so text stays upright), also while paused.
 *  - bCurved: cylinder geometry (hub), CurveArcAngle degrees of arc.
 *  - The widget's front faces the actor's +X.
 *
 * Owns: the panel component, the widget instance (through it) and a viewmodel it created.
 * Must not: hold training state; that belongs in the viewmodel's model.
 * Threading: game thread only.
 */
UCLASS(ClassGroup = "MedXR")
class MEDXRUI_API AMedXRWorldPanel : public AActor
{
	GENERATED_BODY()

public:
	AMedXRWorldPanel();

	UFUNCTION(BlueprintPure, Category = "MedXR|Panel")
	UMedXRPanelComponent* GetPanel() const { return Panel; }

	UFUNCTION(BlueprintPure, Category = "MedXR|Panel")
	UUserWidget* GetWidget() const;

	UFUNCTION(BlueprintPure, Category = "MedXR|Panel")
	UMedXRViewModel* GetViewModel() const { return ViewModel; }

	template <typename T>
	T* GetViewModelAs() const { return Cast<T>(ViewModel); }

	/** Shows a viewmodel owned elsewhere. The panel will not initialise or deinitialise it. Null clears. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void SetViewModel(UMedXRViewModel* InViewModel);

	/** Creates, initialises and shows a panel-owned viewmodel of InClass (deinitialised on swap or EndPlay). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	UMedXRViewModel* CreateViewModel(TSubclassOf<UMedXRViewModel> InClass);

	/** Replaces the widget and gives the new one the current viewmodel. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void SetWidgetClass(TSubclassOf<UUserWidget> InWidgetClass);

	/** Moves the panel PlacementDistance in front of the player's eyes, PlacementDrop below them, facing the player. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void PlaceInFrontOfPlayer();

	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void SetFacePlayer(bool bInFacePlayer);

	//~ Begin AActor interface
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor interface

protected:
	//~ Begin AActor interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End AActor interface

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MedXR|Panel")
	TObjectPtr<UMedXRPanelComponent> Panel;

	/** Widget shown on the panel. Usually a UMedXRView or UMedXRScreen subclass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Panel")
	TSubclassOf<UUserWidget> WidgetClass;

	/** Viewmodel created at BeginPlay. Leave empty when a station calls SetViewModel instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Panel")
	TSubclassOf<UMedXRViewModel> ViewModelClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement")
	bool bPlaceInFrontOfPlayer = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement", meta = (Units = "cm"))
	float PlacementDistance = 125.f;

	/** How far below eye height the panel's centre sits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement", meta = (Units = "cm"))
	float PlacementDrop = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement")
	bool bFacePlayer = false;

	/** Cylinder geometry, for the wide hub panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement")
	bool bCurved = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Placement", meta = (EditCondition = "bCurved", ClampMin = "1", ClampMax = "180", Units = "deg"))
	double CurveArcAngle = 60.0;

private:
	/** Deinitialises the current viewmodel if the panel owns it, then makes InViewModel current and applies it. */
	void SwapViewModel(UMedXRViewModel* InViewModel, bool bOwned);
	void ApplyViewModelToWidget();
	bool GetPlayerEyes(FVector& OutLocation, FRotator& OutRotation) const;
	void TurnToFace(const FVector& EyeLocation);

	UPROPERTY(Transient)
	TObjectPtr<UMedXRViewModel> ViewModel;

	bool bOwnsViewModel = false;
};
