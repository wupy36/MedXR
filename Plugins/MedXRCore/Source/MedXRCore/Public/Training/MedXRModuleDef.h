#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Training/MedXRTrainingTypes.h"
#include "MedXRModuleDef.generated.h"

/**
 * One training module on the hub. Modules are data: adding a third skill is a new asset in /Game/MedXR/Modules
 * plus a level, with no menu code (the hub lists every MedXRModule primary asset, sorted by SortOrder).
 */
UCLASS(BlueprintType)
class MEDXRCORE_API UMedXRModuleDef : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module")
	FText DisplayName;

	/** One line on the card. Says what the learner does. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module")
	TSoftObjectPtr<UWorld> Level;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module", meta = (ClampMin = "1", Units = "Minutes"))
	int32 EstMinutes = 15;

	/** Steps shown as the card's progress bar. Stations report progress against this count. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module", meta = (ClampMin = "1"))
	int32 StepCount = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module")
	EMedXRModuleArt Art = EMedXRModuleArt::None;

	/** Locked cards show "Coming soon" and cannot be selected. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module")
	bool bLocked = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Module")
	int32 SortOrder = 0;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
