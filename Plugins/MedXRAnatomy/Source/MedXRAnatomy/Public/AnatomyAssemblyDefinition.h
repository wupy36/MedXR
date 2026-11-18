#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AnatomyAssemblyDefinition.generated.h"

class UStaticMesh;

/** One part of an anatomy assembly. Target transform is relative to the assembly root, in true cm (1 UU = 1 cm). */
USTRUCT(BlueprintType)
struct MEDXRANATOMY_API FAnatomyPartDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FText Label;

	/** Optional ontology ID, e.g. FMA:13072 (L1 vertebra). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FString OntologyId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FTransform TargetRelative;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part", meta = (ClampMin = "0.1", Units = "mm"))
	float PosToleranceMm = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part", meta = (ClampMin = "0.1", Units = "deg"))
	float RotToleranceDeg = 8.f;
};

/**
 * A complete anatomy set, built by the import pipeline (tools/prep_parts.py -> Content/Python/medxr_import.py).
 * A medical illustrator can add a set without an engineer: run the importer, then fix whatever the validator reports.
 */
UCLASS(BlueprintType)
class MEDXRANATOMY_API UAnatomyAssemblyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assembly")
	FText DisplayName;

	/** Dataset source and licence, shown in credits. Required for CC BY / CC BY-SA data. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assembly", meta = (MultiLine = true))
	FText Attribution;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assembly")
	TArray<FAnatomyPartDef> Parts;

	/** Quest triangle budget for this station (LOD0, all parts). */
	UPROPERTY(EditAnywhere, Category = "Budget")
	int32 MaxTrianglesTotal = 300000;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("AnatomyAssembly"), GetFName()); }

	/** Sum of LOD0 triangles over all parts (0 for missing meshes). */
	UFUNCTION(BlueprintPure, Category = "Budget")
	int32 CountTriangles() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
