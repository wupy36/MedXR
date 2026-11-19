#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VentilatorActor.generated.h"

class UCableComponent;
class UMedXRDialComponent;
class UMedXRGrabbableComponent;
class UMedXRPanelComponent;
class UMedXRPokeButtonComponent;
class UMedXRSnapTargetComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UVentGuideViewModel;
class UVentilatorController;
class UVentScenarioDefinition;
class UVentScreenViewModel;

/**
 * The ventilator station prop: housing, three dials, four buttons and a breathing-circuit connector that snaps into
 * a port, plus two MedXRUI panels: the ventilator screen floating behind the device and the guide beside it.
 * Placeholder geometry uses engine basic shapes; swap meshes in a Blueprint child.
 *
 * Dials and the Mode button go through the controller's Adjust* entry points, so with bRequireConfirm they only
 * propose; the learner applies them with Confirm on the screen. Dial labels show the pending values, and Cancel
 * (OnPendingChanged) turns the dials back to the applied values.
 *
 * Owns: wiring inputs (dials/buttons/socket) to the controller, the two panel viewmodels, and keeping labels current.
 * Must not: contain simulation logic (that is UVentilatorController / FLungModel).
 * Threading: game thread.
 */
UCLASS()
class MEDXRVENTILATOR_API AVentilatorActor : public AActor
{
	GENERATED_BODY()

public:
	AVentilatorActor();

	/** Optional scenario started from the Scenario button or the guide's step 6. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Vent")
	TObjectPtr<UVentScenarioDefinition> Scenario;

	UFUNCTION(BlueprintPure, Category = "MedXR|Vent")
	UVentilatorController* GetController() const { return Controller; }

	UVentScreenViewModel* GetScreenViewModel() const { return ScreenViewModel; }
	UVentGuideViewModel* GetGuideViewModel() const { return GuideViewModel; }

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION() void HandlePrimaryDial(UMedXRDialComponent* Dial, float Value);
	UFUNCTION() void HandlePEEPDial(UMedXRDialComponent* Dial, float Value);
	UFUNCTION() void HandleRateDial(UMedXRDialComponent* Dial, float Value);
	UFUNCTION() void HandlePower(UMedXRPokeButtonComponent* Button);
	UFUNCTION() void HandleStartStop(UMedXRPokeButtonComponent* Button);
	UFUNCTION() void HandleMode(UMedXRPokeButtonComponent* Button);
	UFUNCTION() void HandleScenario(UMedXRPokeButtonComponent* Button);
	UFUNCTION() void HandleConnectorSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg);
	UFUNCTION() void HandleConnectorUnsnap(UMedXRGrabbableComponent* Grabbable);
	UFUNCTION() void HandlePendingChanged();

	void StartScenario();
	void ConfigureDials();
	void ConfigurePrimaryDial();
	void RefreshLabels();
	void ShowOnPanel(UMedXRPanelComponent* Panel, class UMedXRViewModel* ViewModel);

	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<UStaticMeshComponent> Housing;
	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<UVentilatorController> Controller;

	/** The ventilator screen (UVentScreen, 1040 px = 104 cm), floating above and behind the housing. */
	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI") TObjectPtr<UMedXRPanelComponent> ScreenPanel;

	/** The guide StepCard (520 px), beside the device. */
	UPROPERTY(VisibleAnywhere, Category = "MedXR|UI") TObjectPtr<UMedXRPanelComponent> GuidePanel;

	UPROPERTY(Transient) TObjectPtr<UVentScreenViewModel> ScreenViewModel;
	UPROPERTY(Transient) TObjectPtr<UVentGuideViewModel> GuideViewModel;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRDialComponent> PrimaryDial; // Vt (VC) or Pinsp (PC)
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRDialComponent> PEEPDial;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRDialComponent> RateDial;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UTextRenderComponent> PrimaryLabel;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UTextRenderComponent> PEEPLabel;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UTextRenderComponent> RateLabel;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRPokeButtonComponent> PowerButton;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRPokeButtonComponent> StartStopButton;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRPokeButtonComponent> ModeButton;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UMedXRPokeButtonComponent> ScenarioButton;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Controls") TObjectPtr<UTextRenderComponent> ButtonLabels;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Circuit") TObjectPtr<UMedXRSnapTargetComponent> CircuitPort;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Circuit") TObjectPtr<UStaticMeshComponent> Connector;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Circuit") TObjectPtr<UMedXRGrabbableComponent> ConnectorGrab;
	UPROPERTY(VisibleAnywhere, Category = "MedXR|Circuit") TObjectPtr<UCableComponent> Hose;
};
