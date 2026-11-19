#include "Style/MedXRButtonStyles.h"

#include "Style/MedXRStyle.h"
#include "Style/MedXRTextStyles.h"
#include "Style/MedXRTokens.h"

namespace
{
	constexpr float HoverOutlinePx = 3.f;

	FLinearColor Darken(const FLinearColor& C, float Factor)
	{
		return FLinearColor(C.R * Factor, C.G * Factor, C.B * Factor, C.A);
	}

	void ApplyTarget(UCommonButtonStyle& Style)
	{
		Style.MinWidth = static_cast<int32>(MedXRTokens::XR::TargetMinPx);
		Style.MinHeight = static_cast<int32>(MedXRTokens::XR::TargetMinPx);
		Style.MaxWidth = 0;
		Style.MaxHeight = 0;
	}
}

void UMedXRButtonStyle::ConfigureFilled(const FLinearColor& Fill, const FLinearColor& PressedFill, TSubclassOf<UCommonTextStyle> TextStyle)
{
	using namespace MedXRStyle;
	const float R = MedXRTokens::Radius::RadiusMd;
	const FLinearColor Ink = Color(EMedXRColor::Ink);

	bSingleMaterial = false;
	NormalBase = Rounded(Fill, R);
	NormalHovered = Rounded(Fill, R, Ink, HoverOutlinePx);
	NormalPressed = Rounded(PressedFill, R, Ink, HoverOutlinePx);
	// Buttons are not selectable by default; selected brushes mirror normal so a stray selection never changes the look.
	SelectedBase = NormalBase;
	SelectedHovered = NormalHovered;
	SelectedPressed = NormalPressed;
	Disabled = Rounded(Color(EMedXRColor::Surface200), R);

	ButtonPadding = FMargin(MedXRTokens::Space::Space6, 0.f);
	CustomPadding = FMargin(0.f);
	ApplyTarget(*this);

	NormalTextStyle = TextStyle;
	NormalHoveredTextStyle = TextStyle;
	SelectedTextStyle = TextStyle;
	SelectedHoveredTextStyle = TextStyle;
	DisabledTextStyle = UMedXRTextStyle_LabelMuted::StaticClass();
}

UMedXRButtonStyle_Primary::UMedXRButtonStyle_Primary()
{
	const FLinearColor Teal = MedXRStyle::Color(EMedXRColor::BrandTeal);
	ConfigureFilled(Teal, Darken(Teal, 0.82f), UMedXRTextStyle_LabelOnAccent::StaticClass());
}

UMedXRButtonStyle_Secondary::UMedXRButtonStyle_Secondary()
{
	const FLinearColor Raised = MedXRStyle::Color(EMedXRColor::Surface200);
	ConfigureFilled(Raised, MedXRStyle::Color(EMedXRColor::Surface000), UMedXRTextStyle_Label::StaticClass());
}

UMedXRButtonStyle_Danger::UMedXRButtonStyle_Danger()
{
	const FLinearColor Red = MedXRStyle::Color(EMedXRColor::SignalRed);
	ConfigureFilled(Red, Darken(Red, 0.82f), UMedXRTextStyle_LabelOnAccent::StaticClass());
}

UMedXRButtonStyle_Segment::UMedXRButtonStyle_Segment()
{
	using namespace MedXRStyle;
	const float R = MedXRTokens::Radius::RadiusSm;
	const FLinearColor Clear = FLinearColor::Transparent;
	const FLinearColor Ink = Color(EMedXRColor::Ink);
	const FLinearColor Teal = Color(EMedXRColor::BrandTeal);

	bSingleMaterial = false;
	NormalBase = Rounded(Clear, R);
	NormalHovered = Rounded(Clear, R, Ink, HoverOutlinePx);
	NormalPressed = Rounded(Color(EMedXRColor::Surface100), R, Ink, HoverOutlinePx);
	SelectedBase = Rounded(Teal, R);
	SelectedHovered = Rounded(Teal, R, Ink, HoverOutlinePx);
	SelectedPressed = Rounded(Teal, R, Ink, HoverOutlinePx);
	Disabled = Rounded(Clear, R);

	ButtonPadding = FMargin(MedXRTokens::Space::Space4, MedXRTokens::Space::Space2);
	CustomPadding = FMargin(0.f);
	ApplyTarget(*this);
	MinWidth = 168;

	NormalTextStyle = UMedXRTextStyle_Label::StaticClass();
	NormalHoveredTextStyle = UMedXRTextStyle_Label::StaticClass();
	SelectedTextStyle = UMedXRTextStyle_LabelOnAccent::StaticClass();
	SelectedHoveredTextStyle = UMedXRTextStyle_LabelOnAccent::StaticClass();
	DisabledTextStyle = UMedXRTextStyle_LabelMuted::StaticClass();
}

UMedXRButtonStyle_CardFace::UMedXRButtonStyle_CardFace()
{
	using namespace MedXRStyle;
	bSingleMaterial = false;
	NormalBase = NoDraw();
	NormalHovered = NoDraw();
	NormalPressed = NoDraw();
	SelectedBase = NoDraw();
	SelectedHovered = NoDraw();
	SelectedPressed = NoDraw();
	Disabled = NoDraw();
	ButtonPadding = FMargin(0.f);
	CustomPadding = FMargin(0.f);
	ApplyTarget(*this);
	NormalTextStyle = UMedXRTextStyle_Heading::StaticClass();
	NormalHoveredTextStyle = NormalTextStyle;
	SelectedTextStyle = NormalTextStyle;
	SelectedHoveredTextStyle = NormalTextStyle;
	DisabledTextStyle = NormalTextStyle;
}
