#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Math/MedXRSnapMath.h"
#include "MedXRSnapTargetComponent.generated.h"

class UPrimitiveComponent;

/**
 * Where a part belongs. Attach it under the assembly root with relative transform = the part's target.
 * Owns: tolerance, evaluation (assembly-local, mm-true under scale), and committing a snap (attach + align).
 * Must not: decide what a successful snap means for scoring; that is the station's job via the grabbable's delegate.
 * Threading: game thread.
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRCORE_API UMedXRSnapTargetComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Snap", meta = (ClampMin = "0", Units = "mm"))
	float PosToleranceMm = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Snap", meta = (ClampMin = "0", Units = "deg"))
	float RotToleranceDeg = 8.f;

	/** Relative scale the part takes when snapped (1 = follows the assembly's scale exactly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Snap")
	FVector SnappedScale = FVector::OneVector;

	/** Evaluate a part's world transform against this target, in the frame of this component's attach parent. */
	FMedXRSnapResult Evaluate(const FTransform& PartWorld) const;

	UFUNCTION(BlueprintCallable, Category = "MedXR|Snap")
	bool EvaluateBP(const FTransform& PartWorld, float& OutPosErrMm, float& OutRotErrDeg) const;

	/** Attach Part here and zero its relative transform, so it follows the assembly when that is moved or scaled. */
	void Commit(UPrimitiveComponent* Part);

	UFUNCTION(BlueprintPure, Category = "MedXR|Snap")
	bool IsOccupied() const { return Occupant.IsValid(); }

	void ClearOccupant() { Occupant.Reset(); }

private:
	TWeakObjectPtr<UPrimitiveComponent> Occupant;
};
