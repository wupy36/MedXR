#include "Widgets/MedXRText.h"

#include "Style/MedXRTextStyles.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

UMedXRText::UMedXRText(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// The style class is applied in SynchronizeProperties (virtual calls are unsafe here).
}

void UMedXRText::SynchronizeProperties()
{
	if (bApplying)
	{
		Super::SynchronizeProperties();
		return;
	}
	ApplyStyle();
}

void UMedXRText::ApplyStyle()
{
	TGuardValue<bool> Guard(bApplying, true);
	SetStyle(StyleClassOverride ? StyleClassOverride : MedXRStyle::TextStyleClass(TypeStyle));
	const bool bCaps = CapsOverride.Get(TypeStyle == EMedXRTypeStyle::Label);
	SetTextTransformPolicy(bCaps ? ETextTransformPolicy::ToUpper : ETextTransformPolicy::None);
	Super::SynchronizeProperties();

	if (!TypefaceOverride.IsNone())
	{
		FSlateFontInfo FontInfo = GetFont();
		FontInfo.TypefaceFontName = TypefaceOverride;
		SetFont(FontInfo);
	}

	// The style sets the colour; an override is applied after it.
	if (ExplicitColor.IsSet())
	{
		SetColorAndOpacity(FSlateColor(ExplicitColor.GetValue()));
	}
	else if (bOverrideColor)
	{
		SetColorAndOpacity(FSlateColor(MedXRStyle::Color(ColorToken)));
	}
}

void UMedXRText::SetTypeStyle(EMedXRTypeStyle InStyle)
{
	TypeStyle = InStyle;
	ApplyStyle();
}

void UMedXRText::SetStyleClass(TSubclassOf<UCommonTextStyle> InStyleClass)
{
	StyleClassOverride = InStyleClass;
	ApplyStyle();
}

void UMedXRText::SetColorToken(EMedXRColor InToken)
{
	bOverrideColor = true;
	ColorToken = InToken;
	ExplicitColor.Reset();
	ApplyStyle();
}

void UMedXRText::ClearColorOverride()
{
	bOverrideColor = false;
	ExplicitColor.Reset();
	ApplyStyle();
}

void UMedXRText::SetOverrideColor(const FLinearColor& InColor)
{
	ExplicitColor = InColor;
	ApplyStyle();
}

void UMedXRText::SetCaps(bool bInCaps)
{
	CapsOverride = bInCaps;
	ApplyStyle();
}

void UMedXRText::SetTypeface(FName InTypeface)
{
	TypefaceOverride = InTypeface;
	ApplyStyle();
}

#if WITH_EDITOR
const FText UMedXRText::GetPaletteCategory()
{
	return LOCTEXT("PaletteMedXR", "MedXR");
}
#endif

#undef LOCTEXT_NAMESPACE
