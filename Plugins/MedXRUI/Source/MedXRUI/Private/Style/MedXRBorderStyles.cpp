#include "Style/MedXRBorderStyles.h"

#include "Style/MedXRStyle.h"
#include "Style/MedXRTokens.h"

using namespace MedXRStyle;

UMedXRBorderStyle_Panel::UMedXRBorderStyle_Panel()
{
	Background = Rounded(Color(EMedXRColor::Surface100), MedXRTokens::Radius::RadiusLg, Color(EMedXRColor::Surface200), 2.f);
}

UMedXRBorderStyle_PanelPlain::UMedXRBorderStyle_PanelPlain()
{
	Background = Rounded(Color(EMedXRColor::Surface100), MedXRTokens::Radius::RadiusLg);
}

UMedXRBorderStyle_Raised::UMedXRBorderStyle_Raised()
{
	Background = Rounded(Color(EMedXRColor::Surface200), MedXRTokens::Radius::RadiusMd);
}

UMedXRBorderStyle_Well::UMedXRBorderStyle_Well()
{
	Background = Rounded(Color(EMedXRColor::Surface000), MedXRTokens::Radius::RadiusMd);
}

UMedXRBorderStyle_ArtWell::UMedXRBorderStyle_ArtWell()
{
	const float R = MedXRTokens::Radius::RadiusLg;
	Background = RoundedCorners(Color(EMedXRColor::Surface000), FVector4(R, R, 0.f, 0.f));
}

UMedXRBorderStyle_Chip::UMedXRBorderStyle_Chip()
{
	Background = Rounded(Color(EMedXRColor::Surface200), MedXRTokens::Radius::RadiusSm);
}
