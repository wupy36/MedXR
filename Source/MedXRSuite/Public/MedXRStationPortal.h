#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MedXRStationPortal.generated.h"

class UMedXRPokeButtonComponent;
class UTextRenderComponent;

/**
 * Hub kiosk: a poke button that loads a station level.
 * Owns: its button and label. Must not: know anything about what the station does.
 * Threading: game thread only.
 */
UCLASS()
class AMedXRStationPortal : public AActor
{
	GENERATED_BODY()

public:
	AMedXRStationPortal();

	UPROPERTY(EditAnywhere, Category = "MedXR")
	TSoftObjectPtr<UWorld> StationLevel;

	UPROPERTY(EditAnywhere, Category = "MedXR")
	FText DisplayName = NSLOCTEXT("MedXR", "Station", "Station");

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandlePressed(UMedXRPokeButtonComponent* Button);

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> Pedestal;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRPokeButtonComponent> Button;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UTextRenderComponent> Label;
};
