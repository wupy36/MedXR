#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Style/MedXRVectorArt.h"
#include "MedXRButton.generated.h"

class UMedXRIcon;
class UMedXRText;
class UHorizontalBox;
class UVerticalBox;

/** Button variants from the design system. Segment is one option of a SegmentedControl. */
UENUM(BlueprintType)
enum class EMedXRButtonVariant : uint8
{
	Primary,
	Secondary,
	Danger,
	Segment,
};

/**
 * The design system Button: optional leading icon, a label in caps, and (Segment only) a caption hint under it.
 * The CommonUI button style supplies backgrounds and per-state text styles; the icon follows the text colour.
 *
 * Works as a plain native class (it builds its own tree) or as the parent of a Widget Blueprint whose tree
 * contains widgets named "Label", "Hint" and "Icon" (all optional).
 */
UCLASS(meta = (DisplayName = "MedXR Button"))
class MEDXRUI_API UMedXRButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMedXRButton(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Button")
	void SetLabel(const FText& InLabel);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Button")
	void SetHint(const FText& InHint);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Button")
	void SetVariant(EMedXRButtonVariant InVariant);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Button")
	void SetIcon(EMedXRIcon InIcon);

	const FText& GetLabel() const { return Label; }
	EMedXRButtonVariant GetVariant() const { return Variant; }

	static TSubclassOf<UCommonButtonStyle> StyleForVariant(EMedXRButtonVariant InVariant);

	virtual bool Initialize() override;
	virtual void SynchronizeProperties() override;

protected:
	virtual void NativeOnCurrentTextStyleChanged() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Button")
	FText Label;

	/** Second line in caption style (SegmentedControl options). Empty hides it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Button")
	FText Hint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Button")
	EMedXRButtonVariant Variant = EMedXRButtonVariant::Secondary;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Button")
	EMedXRIcon Icon = EMedXRIcon::None;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Button", meta = (BindWidgetOptional))
	TObjectPtr<UMedXRText> LabelText;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Button", meta = (BindWidgetOptional))
	TObjectPtr<UMedXRText> HintText;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Button", meta = (BindWidgetOptional))
	TObjectPtr<UMedXRIcon> IconWidget;

private:
	void BuildDefaultTree();
	void ApplyContent();
	void ApplyTextStyle();
};
