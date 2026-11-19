#include "Widgets/MedXRIcon.h"

#include "Slate/SMedXRVectorArt.h"

#define LOCTEXT_NAMESPACE "MedXRUI"

TSharedRef<SWidget> UMedXRIcon::RebuildWidget()
{
	MyArt = SNew(SMedXRVectorArt)
		.Art(ResolveArt())
		.Color(GetResolvedColor())
		.AccentColor(MedXRStyle::Color(AccentToken))
		.DesiredSize(Size)
		.StrokeScale(StrokeScale);
	return MyArt.ToSharedRef();
}

void UMedXRIcon::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (MyArt.IsValid())
	{
		MyArt->SetArt(ResolveArt());
		MyArt->SetColor(FSlateColor(GetResolvedColor()));
		MyArt->SetAccentColor(FSlateColor(MedXRStyle::Color(AccentToken)));
		MyArt->SetDesiredSize(Size);
	}
}

void UMedXRIcon::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyArt.Reset();
}

FMedXRVectorArt UMedXRIcon::ResolveArt() const
{
	if (CustomArt.IsSet())
	{
		return CustomArt.GetValue();
	}
	if (ModuleArt != EMedXRModuleArt::None)
	{
		return MedXRVectorArt::ModuleArt(ModuleArt);
	}
	return MedXRVectorArt::Icon(Icon);
}

FLinearColor UMedXRIcon::GetResolvedColor() const
{
	return ColorOverride.IsSet() ? ColorOverride.GetValue() : MedXRStyle::Color(ColorToken);
}

void UMedXRIcon::SetIcon(EMedXRIcon InIcon)
{
	Icon = InIcon;
	ModuleArt = EMedXRModuleArt::None;
	CustomArt.Reset();
	if (MyArt.IsValid()) MyArt->SetArt(ResolveArt());
}

void UMedXRIcon::SetModuleArt(EMedXRModuleArt InArt)
{
	ModuleArt = InArt;
	CustomArt.Reset();
	if (MyArt.IsValid()) MyArt->SetArt(ResolveArt());
}

void UMedXRIcon::SetCustomArt(const FMedXRVectorArt& InArt)
{
	CustomArt = InArt;
	if (MyArt.IsValid()) MyArt->SetArt(InArt);
}

void UMedXRIcon::SetColorToken(EMedXRColor InToken)
{
	ColorToken = InToken;
	ColorOverride.Reset();
	if (MyArt.IsValid()) MyArt->SetColor(FSlateColor(GetResolvedColor()));
}

void UMedXRIcon::SetColor(FLinearColor InColor)
{
	ColorOverride = InColor;
	if (MyArt.IsValid()) MyArt->SetColor(FSlateColor(InColor));
}

void UMedXRIcon::SetAccentToken(EMedXRColor InToken)
{
	AccentToken = InToken;
	if (MyArt.IsValid()) MyArt->SetAccentColor(FSlateColor(MedXRStyle::Color(InToken)));
}

void UMedXRIcon::SetSize(FVector2D InSize)
{
	Size = InSize;
	if (MyArt.IsValid()) MyArt->SetDesiredSize(InSize);
}

#if WITH_EDITOR
const FText UMedXRIcon::GetPaletteCategory()
{
	return LOCTEXT("PaletteMedXR", "MedXR");
}
#endif

#undef LOCTEXT_NAMESPACE
