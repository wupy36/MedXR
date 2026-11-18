#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Input/MedXRInputSource.h"
#include "MedXRPawn.generated.h"

class UCameraComponent;
class UMedXRInteractorComponent;
class UMedXRPokeButtonComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UInputMappingContext;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMedXRReturnToHub);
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

	/** Generic wrist toggle (stations decide its meaning, e.g. ghost targets on/off). */
	UPROPERTY(BlueprintAssignable, Category = "MedXR")
	FOnMedXRWristToggle OnWristToggleChanged;

	UFUNCTION(BlueprintPure, Category = "MedXR")
	UMedXRInteractorComponent* GetInteractor(EControllerHand Hand) const;

	/** Eye height used when no HMD is present (desktop debugging). */
	UPROPERTY(EditAnywhere, Category = "MedXR", meta = (Units = "cm"))
	float DesktopEyeHeightCm = 165.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;

private:
	void CreateInputSources();

	UFUNCTION()
	void HandleHubPressed(UMedXRPokeButtonComponent* Button);

	UFUNCTION()
	void HandleTogglePressed(UMedXRPokeButtonComponent* Button);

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

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<USceneComponent> WristMenu;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UMedXRPokeButtonComponent> HubButton;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UMedXRPokeButtonComponent> ToggleButton;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UTextRenderComponent> HubLabel;

	UPROPERTY(VisibleAnywhere, Category = "MedXR|Wrist")
	TObjectPtr<UTextRenderComponent> ToggleLabel;

	/** Keeps the loaded Enhanced Input assets alive. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedInputAssets;

	TUniquePtr<IMedXRInputSource> ControllerSource;
	TUniquePtr<IMedXRInputSource> HandSource;
};
