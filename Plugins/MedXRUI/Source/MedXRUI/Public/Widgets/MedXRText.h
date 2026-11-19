#pragma once

#include "CoreMinimal.h"
#include "CommonTextBlock.h"
#include "Style/MedXRStyle.h"
#include "MedXRText.generated.h"

/**
 * Text in one of the design system's type styles. Picks the matching CommonUI text style class, so the font,
 * size and line height always come from the tokens. Label style is drawn in capitals.
 * Colour comes from the style unless bOverrideColor is set (state colours: amber, red, teal).
 */
UCLASS(meta = (DisplayName = "MedXR Text"))
class MEDXRUI_API UMedXRText : public UCommonTextBlock
{
	GENERATED_BODY()

public:
	UMedXRText(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Text")
	void SetTypeStyle(EMedXRTypeStyle InStyle);

	/** Uses an explicit CommonUI text style class (e.g. the button's current state style). Null reverts to TypeStyle. */
	void SetStyleClass(TSubclassOf<UCommonTextStyle> InStyleClass);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Text")
	void SetColorToken(EMedXRColor InToken);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Text")
	void ClearColorOverride();

	/** Explicit colour (e.g. the colour of a button's current text style). */
	void SetOverrideColor(const FLinearColor& InColor);

	/** Upper-case on/off regardless of type style (segment names are Label metrics without caps). */
	void SetCaps(bool bInCaps);

	/** Swaps the typeface ("Regular", "Bold"; mono: "SemiBold") keeping the style's size, e.g. 20 px bold alarm titles. */
	void SetTypeface(FName InTypeface);

	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Text")
	EMedXRTypeStyle TypeStyle = EMedXRTypeStyle::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Text", meta = (InlineEditConditionToggle))
	bool bOverrideColor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Text", meta = (EditCondition = "bOverrideColor"))
	EMedXRColor ColorToken = EMedXRColor::Ink;

private:
	void ApplyStyle();

	UPROPERTY(Transient)
	TSubclassOf<UCommonTextStyle> StyleClassOverride;

	TOptional<FLinearColor> ExplicitColor;
	TOptional<bool> CapsOverride;
	FName TypefaceOverride;
	bool bApplying = false;
};
