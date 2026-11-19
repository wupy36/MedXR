#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MedXRProgressBars.generated.h"

class SMedXRProgressBars;

/**
 * Segmented step progress (StepCard, ModuleCard): one 6 px bar per step, 8 px gap, radius 3.
 * Done steps are brand-teal, the rest surface-200. Fills the width it is given.
 */
UCLASS(meta = (DisplayName = "MedXR Progress Bars"))
class MEDXRUI_API UMedXRProgressBars : public UWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "MedXR|Progress")
	void SetProgress(int32 InDone, int32 InTotal);

	int32 GetDone() const { return Done; }
	int32 GetTotal() const { return Total; }

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Progress", meta = (ClampMin = "0"))
	int32 Done = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Progress", meta = (ClampMin = "0"))
	int32 Total = 5;

private:
	TSharedPtr<SMedXRProgressBars> MyBars;
};
