#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "MedXRStepCard.generated.h"

class UHorizontalBox;
class UMedXRButton;
class UMedXRProgressBars;
class UMedXRStepViewModel;
class UMedXRText;

/**
 * StepCard (520 px panel): step progress, "Module · Step n of N", title, body and up to two actions
 * (secondary left, primary right). One instruction per card.
 *
 * Viewmodel: UMedXRStepViewModel. Buttons call Primary()/Secondary(); empty labels hide them.
 */
UCLASS(meta = (DisplayName = "MedXR Step Card"))
class MEDXRUI_API UMedXRStepCard : public UMedXRView
{
	GENERATED_BODY()

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	void HandlePrimary();
	void HandleSecondary();

	UPROPERTY(Transient) TObjectPtr<UMedXRProgressBars> Progress;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> StepText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> BodyText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Actions;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> SecondaryButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> PrimaryButton;
};
