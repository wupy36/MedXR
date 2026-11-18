#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VentilatorActor.generated.h"

class UCableComponent;
class UMedXRDialComponent;
class UMedXRGrabbableComponent;
class UMedXRPokeButtonComponent;
class UMedXRSnapTargetComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UVentilatorController;
class UVentScenarioDefinition;
class UWidgetComponent;

/**
 * The ventilator station prop: housing, screen, three dials, three buttons and a breathing-circuit connector
 * that snaps into a port. Placeholder geometry uses engine basic shapes; swap meshes in a Blueprint child.
 * Owns: wiring inputs (dials/buttons/socket) to the controller and keeping labels current.
 * Must not: contain simulation logic (that is UVentilatorController / FLungModel).
 * Threading: game thread.
 */
UCLASS()
class MEDXRVENTILATOR_API AVentilatorActor : public AActor
{
	GENERATED_BODY()

public:
	AVentilatorActor();

	/** Optional scenario started from the Scenario button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Vent")
	TObjectPtr<UVentScenarioDefinition> Scenario;

	UFUNCTION(BlueprintPure, Category = "MedXR|Vent")
	UVentilatorController* GetController() const { return Controller; }

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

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

	void ConfigurePrimaryDial();
	void RefreshLabels();

	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<UStaticMeshComponent> Housing;
	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<UWidgetComponent> Screen;
	UPROPERTY(VisibleAnywhere, Category = "MedXR") TObjectPtr<UVentilatorController> Controller;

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
