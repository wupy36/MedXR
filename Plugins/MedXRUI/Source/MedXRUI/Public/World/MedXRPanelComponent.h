#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "MedXRPanelComponent.generated.h"

/**
 * World-space widget surface for every MedXR panel.
 *
 * Defaults (set in the constructor, still editable per instance):
 *  - Scale 0.1, so 1 widget px = 1 mm. Design-system sizes (a 520 px StepCard) are physical sizes (52 cm).
 *  - Drawn at the widget's desired size on a transparent background (BlendMode Transparent, BackgroundColor alpha 0).
 *  - Ticks while the game is paused, and widget time is real time, so the pause panel animates and takes input.
 *  - Collision is query-only and blocks only ECC_Visibility, the channel the pawn's UWidgetInteractionComponent traces.
 *    Everything else (hands, physics, the interactor's overlap sweep) ignores it.
 *  - Redraw rate: UMedXRUISettings::PanelRedrawHz (30 Hz), unless RedrawHzOverride is set. Applied in OnRegister.
 *
 * Owns: the render target and hit geometry for one widget.
 * Must not: know about viewmodels (AMedXRWorldPanel does that) or move itself.
 * Threading: game thread only.
 */
UCLASS(ClassGroup = "MedXR", meta = (BlueprintSpawnableComponent))
class MEDXRUI_API UMedXRPanelComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UMedXRPanelComponent();

	/** Plane or cylinder (hub). Rebuilds render and collision geometry if already registered. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void SetCurved(bool bInCurved, double InArcAngleDeg = 60.0);

	/** Redraws per second; 0 uses the project setting. Takes effect immediately. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Panel")
	void SetRedrawHzOverride(float InHz);

	//~ Begin UActorComponent interface
	virtual void OnRegister() override;
	//~ End UActorComponent interface

protected:
	/** Redraws per second for this panel only. 0 = UMedXRUISettings::PanelRedrawHz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Panel", meta = (ClampMin = "0", ClampMax = "90", Units = "Hz"))
	float RedrawHzOverride = 0.f;

private:
	void ApplyRedrawRate();
};
