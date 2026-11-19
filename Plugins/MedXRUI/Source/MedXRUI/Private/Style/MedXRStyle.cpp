#include "Style/MedXRStyle.h"

#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Font.h"
#include "Style/MedXRTokens.h"
#include "Styling/CoreStyle.h"

namespace MedXRStyle
{
	namespace
	{
		struct FTypeSpec
		{
			float SizePx;
			float LineHeightPx;
			int32 Weight;
			bool bMono;
			int32 LetterSpacing; // 1/1000 em
		};

		FTypeSpec Spec(EMedXRTypeStyle Style)
		{
			using namespace MedXRTokens::Type;
			switch (Style)
			{
			case EMedXRTypeStyle::Display:       return { DisplaySizePx, DisplayLineHeightPx, DisplayWeight, false, 0 };
			case EMedXRTypeStyle::Title:         return { TitleSizePx, TitleLineHeightPx, TitleWeight, false, 0 };
			case EMedXRTypeStyle::Heading:       return { HeadingSizePx, HeadingLineHeightPx, HeadingWeight, false, 0 };
			case EMedXRTypeStyle::Body:          return { BodySizePx, BodyLineHeightPx, BodyWeight, false, 0 };
			case EMedXRTypeStyle::Label:         return { LabelSizePx, LabelLineHeightPx, LabelWeight, false, 40 }; // 0.04em tracking, set in caps
			case EMedXRTypeStyle::Caption:       return { CaptionSizePx, CaptionLineHeightPx, CaptionWeight, false, 0 };
			case EMedXRTypeStyle::CaptionStrong: return { CaptionSizePx, CaptionLineHeightPx, 700, false, 0 };
			case EMedXRTypeStyle::Vital:         return { VitalSizePx, VitalLineHeightPx, VitalWeight, true, 0 };
			case EMedXRTypeStyle::VitalSmall:    return { CaptionSizePx, CaptionLineHeightPx, 400, true, 0 };
			}
			return { BodySizePx, BodyLineHeightPx, BodyWeight, false, 0 };
		}

		const UObject* LoadFont(const FSoftObjectPath& Path)
		{
			if (Path.IsNull())
			{
				return nullptr;
			}
			if (UObject* Loaded = Path.ResolveObject())
			{
				return Loaded;
			}
			// Quiet: a missing font is expected before the asset script has run; text falls back to the engine font.
			return LoadObject<UFont>(nullptr, *Path.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
	}

	FLinearColor Color(EMedXRColor Token)
	{
		using namespace MedXRTokens::Color;
		switch (Token)
		{
		case EMedXRColor::Surface000:  return Surface000();
		case EMedXRColor::Surface100:  return Surface100();
		case EMedXRColor::Surface200:  return Surface200();
		case EMedXRColor::Ink:         return Ink();
		case EMedXRColor::InkMuted:    return InkMuted();
		case EMedXRColor::BrandTeal:   return BrandTeal();
		case EMedXRColor::Bone:        return Bone();
		case EMedXRColor::SignalAmber: return SignalAmber();
		case EMedXRColor::SignalRed:   return SignalRed();
		case EMedXRColor::SignalCyan:  return SignalCyan();
		}
		return Ink();
	}

	FSlateFontInfo Font(EMedXRTypeStyle Style)
	{
		const FTypeSpec S = Spec(Style);
		const float Points = S.SizePx * PxToPoints;
		const UMedXRUISettings* Settings = GetDefault<UMedXRUISettings>();

		FSlateFontInfo Info;
		if (const UObject* FontObject = LoadFont(S.bMono ? Settings->MonoFont : Settings->SansFont))
		{
			Info = FSlateFontInfo(FontObject, Points);
			Info.TypefaceFontName = S.bMono
				? FName(S.Weight >= 600 ? TEXT("SemiBold") : TEXT("Regular"))
				: FName(S.Weight >= 700 ? TEXT("Bold") : TEXT("Regular"));
		}
		else
		{
			Info = FCoreStyle::GetDefaultFontStyle(S.Weight >= 600 ? "Bold" : "Regular", FMath::RoundToInt(Points));
		}
		Info.LetterSpacing = S.LetterSpacing;
		return Info;
	}

	float LineHeightPercentage(EMedXRTypeStyle Style)
	{
		// Both families have a natural line height of about 1.2 em; scale to the token's line height.
		const FTypeSpec S = Spec(Style);
		return (S.LineHeightPx / S.SizePx) / 1.2f;
	}

	EMedXRColor DefaultColor(EMedXRTypeStyle Style)
	{
		switch (Style)
		{
		case EMedXRTypeStyle::Caption:
		case EMedXRTypeStyle::CaptionStrong:
		case EMedXRTypeStyle::VitalSmall:
			return EMedXRColor::InkMuted;
		default:
			return EMedXRColor::Ink;
		}
	}

	FSlateBrush Rounded(const FLinearColor& Fill, float Radius, const FLinearColor& Outline, float OutlineWidth)
	{
		return FSlateRoundedBoxBrush(Fill, Radius, Outline, OutlineWidth);
	}

	FSlateBrush RoundedCorners(const FLinearColor& Fill, const FVector4& Radii)
	{
		return FSlateRoundedBoxBrush(Fill, Radii);
	}

	FSlateBrush NoDraw()
	{
		return FSlateNoResource();
	}
}
