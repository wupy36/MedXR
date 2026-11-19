#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Interaction/MedXRInteractable.h"
#include "MedXRPokeButtonComponent.generated.h"

class UMedXRPokeButtonComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMedXRButtonEvent, UMedXRPokeButtonComponent*, Button);

/**
 * A physical push button pressed by a fingertip / controller tip.
 * Press fires once the tip passes PressDepthCm behind the surface after approaching from the front;
 * it re-arms when the tip backs out past ReleaseDepthCm (hysteresis, so no chatter).
 * Owns: press state. Must not: know what pressing does.
 * Threading: game thread; updates only while a tip is near (no tick).
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRCORE_API UMedXRPokeButtonComponent : public UStaticMeshComponent, public IMedXRInteractable
{
	GENERATED_BODY()

public:
	UMedXRPokeButtonComponent();

	/** Outward face normal in the button mesh's local frame. Basic-shape cylinders face +Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button")
	FVector OutwardAxisLocal = FVector::UpVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button", meta = (Units = "cm"))
	float PressDepthCm = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button", meta = (Units = "cm"))
	float ReleaseDepthCm = 0.2f;

	/** Minimum real time between presses (real time, so it also runs out while the game is paused). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button", meta = (Units = "s"))
	float CooldownSeconds = 0.25f;

	/**
	 * If true the button can be poked while the game is paused (the interactor ignores every other 3D interactable then).
	 * Only for UI-level controls such as the wrist Menu button, which must be able to close the pause menu.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button")
	bool bWorksWhilePaused = false;

	/** If true the button latches on/off on each press. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Button")
	bool bToggle = false;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Button")
	bool bToggledOn = false;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Button")
	FOnMedXRButtonEvent OnPressed;

	/** Press from code / desktop debugging, without a tracked hand. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Button")
	void Press();

	// IMedXRInteractable
	virtual bool IsPokeable() const override { return true; }
	virtual void OnPokeUpdate(UMedXRInteractorComponent* Interactor, const FVector& TipWorld) override;
	virtual void OnPokeEnd(UMedXRInteractorComponent* Interactor) override;

protected:
	virtual void OnRegister() override;

private:
	float ComputeDepth(const FVector& TipWorld) const;

	bool bArmed = false;   // tip has been in front of the surface
	bool bPressed = false;
	double LastPressTime = -1.0;
};
