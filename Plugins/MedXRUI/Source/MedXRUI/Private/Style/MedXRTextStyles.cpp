#include "Style/MedXRTextStyles.h"

void UMedXRTextStyle::Configure(EMedXRTypeStyle InStyle, EMedXRColor InColor)
{
	TypeStyle = InStyle;
	ColorToken = InColor;
	Font = MedXRStyle::Font(InStyle);
	Color = MedXRStyle::Color(InColor);
	LineHeightPercentage = MedXRStyle::LineHeightPercentage(InStyle);
	ApplyLineHeightToBottomLine = false;
	bUsesDropShadow = false; // flat text: shadows smear in headset lenses
	Margin = FMargin(0.f);
}

UMedXRTextStyle_Display::UMedXRTextStyle_Display()             { Configure(EMedXRTypeStyle::Display, EMedXRColor::Ink); }
UMedXRTextStyle_Title::UMedXRTextStyle_Title()                 { Configure(EMedXRTypeStyle::Title, EMedXRColor::Ink); }
UMedXRTextStyle_Heading::UMedXRTextStyle_Heading()             { Configure(EMedXRTypeStyle::Heading, EMedXRColor::Ink); }
UMedXRTextStyle_Body::UMedXRTextStyle_Body()                   { Configure(EMedXRTypeStyle::Body, EMedXRColor::Ink); }
UMedXRTextStyle_BodyMuted::UMedXRTextStyle_BodyMuted()         { Configure(EMedXRTypeStyle::Body, EMedXRColor::InkMuted); }
UMedXRTextStyle_Label::UMedXRTextStyle_Label()                 { Configure(EMedXRTypeStyle::Label, EMedXRColor::Ink); }
UMedXRTextStyle_LabelOnAccent::UMedXRTextStyle_LabelOnAccent() { Configure(EMedXRTypeStyle::Label, EMedXRColor::Surface000); }
UMedXRTextStyle_LabelMuted::UMedXRTextStyle_LabelMuted()       { Configure(EMedXRTypeStyle::Label, EMedXRColor::InkMuted); }
UMedXRTextStyle_Caption::UMedXRTextStyle_Caption()             { Configure(EMedXRTypeStyle::Caption, EMedXRColor::InkMuted); }
UMedXRTextStyle_CaptionStrong::UMedXRTextStyle_CaptionStrong() { Configure(EMedXRTypeStyle::CaptionStrong, EMedXRColor::InkMuted); }
UMedXRTextStyle_Vital::UMedXRTextStyle_Vital()                 { Configure(EMedXRTypeStyle::Vital, EMedXRColor::Ink); }
UMedXRTextStyle_VitalSmall::UMedXRTextStyle_VitalSmall()       { Configure(EMedXRTypeStyle::VitalSmall, EMedXRColor::InkMuted); }

namespace MedXRStyle
{
	TSubclassOf<UCommonTextStyle> TextStyleClass(EMedXRTypeStyle Style)
	{
		switch (Style)
		{
		case EMedXRTypeStyle::Display:       return UMedXRTextStyle_Display::StaticClass();
		case EMedXRTypeStyle::Title:         return UMedXRTextStyle_Title::StaticClass();
		case EMedXRTypeStyle::Heading:       return UMedXRTextStyle_Heading::StaticClass();
		case EMedXRTypeStyle::Body:          return UMedXRTextStyle_Body::StaticClass();
		case EMedXRTypeStyle::Label:         return UMedXRTextStyle_Label::StaticClass();
		case EMedXRTypeStyle::Caption:       return UMedXRTextStyle_Caption::StaticClass();
		case EMedXRTypeStyle::CaptionStrong: return UMedXRTextStyle_CaptionStrong::StaticClass();
		case EMedXRTypeStyle::Vital:         return UMedXRTextStyle_Vital::StaticClass();
		case EMedXRTypeStyle::VitalSmall:    return UMedXRTextStyle_VitalSmall::StaticClass();
		}
		return UMedXRTextStyle_Body::StaticClass();
	}
}
