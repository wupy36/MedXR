#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "AnatomyGuideWidget.generated.h"

class UMedXRSnapStatus;
class UMedXRStepCard;

/**
 * Guide panel: a StepCard over a SnapStatus. Hands the guide's Step and Snap viewmodels to the two components.
 * Viewmodel: any UMedXRGuideViewModel (the anatomy station uses UAnatomyGuideViewModel). bVisible false collapses it.
 * A Widget Blueprint subclass that authors its own tree replaces the default one (see UMedXRView).
 */
UCLASS(meta = (DisplayName = "MedXR Anatomy Guide"))
class MEDXRANATOMY_API UAnatomyGuideWidget : public UMedXRView
{
	GENERATED_BODY()

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UPROPERTY(Transient) TObjectPtr<UMedXRStepCard> StepCard;
	UPROPERTY(Transient) TObjectPtr<UMedXRSnapStatus> SnapStatus;
};
