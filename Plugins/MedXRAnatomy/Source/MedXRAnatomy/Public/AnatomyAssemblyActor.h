#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnatomyAssemblyActor.generated.h"

class AAnatomyPartActor;
class UAnatomyAssemblyDefinition;
class UBoxComponent;
class UMedXRGrabbableComponent;
class UMedXRSnapTargetComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAnatomyAssemblyCompleted, float, MeanPosErrMm, float, MeanRotErrDeg, float, Seconds);

/**
 * Builds an anatomy station from a UAnatomyAssemblyDefinition: snap targets + ghosts under the assembly root,
 * loose parts scattered on a tray. Tracks completion, misses and placement error.
 * The assembly root is a grab handle (two-hand rotate/scale); snapped parts follow it, and snap tolerances stay mm-true.
 * Owns: spawned parts, ghosts, scoring. Must not: know input devices.
 * Threading: game thread.
 */
UCLASS()
class MEDXRANATOMY_API AAnatomyAssemblyActor : public AActor
{
	GENERATED_BODY()

public:
	AAnatomyAssemblyActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Anatomy")
	TObjectPtr<UAnatomyAssemblyDefinition> Definition;

	/** Where loose parts are scattered, relative to the assembly root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	FVector TrayOffset = FVector(0.0, 45.0, -5.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy", meta = (Units = "cm"))
	float ScatterRadiusCm = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	int32 RandomSeed = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Anatomy")
	bool bShowGhosts = true;

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Anatomy")
	FOnAnatomyAssemblyCompleted OnAssemblyCompleted;

	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void SetGhostsVisible(bool bVisible);

	/** Destroy and respawn all parts (scenario reset). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Anatomy")
	void Rebuild();

	UFUNCTION(BlueprintPure, Category = "MedXR|Anatomy")
	int32 GetPlacedCount() const { return PlacedCount; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Clear();
	void UpdateStatus();

	UFUNCTION()
	void HandlePartSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg);

	UFUNCTION()
	void HandleWristToggle(bool bOn);

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UBoxComponent> AssemblyRoot;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> BasePlate;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> Tray;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRGrabbableComponent> Handle;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UTextRenderComponent> StatusText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AAnatomyPartActor>> PartActors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMedXRSnapTargetComponent>> Targets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Ghosts;

	TArray<bool> Placed;
	int32 PlacedCount = 0;
	int32 Misses = 0;
	float SumPosErr = 0.f;
	float SumRotErr = 0.f;
	float LastPosErr = 0.f;
	float LastRotErr = 0.f;
	double StartTime = 0.0;
};
