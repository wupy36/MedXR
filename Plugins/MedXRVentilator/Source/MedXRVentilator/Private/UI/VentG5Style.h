#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Style/MedXRStyle.h"
#include "Styling/SlateTypes.h"

/**
 * Palette, fonts and small builders for the Hamilton G5-style ventilator screen. The colours follow the G5's
 * blue screen (photos in /Hamilton); nothing here is Hamilton artwork. Sizes are in screen pixels (the screen is
 * UVentScreen::WidthPx x HeightPx and is fitted to the housing's display).
 * Private to the ventilator plugin; game thread only.
 */
namespace VentG5
{
	inline FLinearColor Hex(const TCHAR* InHex) { return FLinearColor(FColor::FromHex(InHex)); }

	inline FLinearColor ScreenBg()     { return Hex(TEXT("0F2C93")); }
	inline FLinearColor WellBg()       { return Hex(TEXT("081A63")); }
	inline FLinearColor WellEdge()     { return Hex(TEXT("2D55C9")); }
	inline FLinearColor Grid()         { return Hex(TEXT("23439F")); }
	inline FLinearColor Ink()          { return Hex(TEXT("FFFFFF")); }
	inline FLinearColor InkLabel()     { return Hex(TEXT("A9C4FF")); }
	inline FLinearColor InkDim()       { return Hex(TEXT("6F8BD6")); }
	inline FLinearColor Pill()         { return Hex(TEXT("3A86E6")); }
	inline FLinearColor PillEdge()     { return Hex(TEXT("A6D3FF")); }
	inline FLinearColor PillActive()   { return Hex(TEXT("1C5FC4")); }
	inline FLinearColor Control()      { return Hex(TEXT("2B72D9")); }
	inline FLinearColor ControlEdge()  { return Hex(TEXT("C2E3FF")); }
	inline FLinearColor Pending()      { return Hex(TEXT("F5B400")); }
	inline FLinearColor PendingInk()   { return Hex(TEXT("1A1300")); }
	inline FLinearColor Confirmed()    { return Hex(TEXT("3DDC84")); }
	inline FLinearColor AlarmHigh()    { return Hex(TEXT("D91E18")); }
	inline FLinearColor AlarmMedium()  { return Hex(TEXT("F2CC1B")); }
	inline FLinearColor AlarmInkDark() { return Hex(TEXT("1A1300")); }
	inline FLinearColor TracePaw()     { return Hex(TEXT("F2E65A")); }
	inline FLinearColor TraceFlow()    { return Hex(TEXT("FF6FB0")); }
	inline FLinearColor TraceVolume()  { return Hex(TEXT("7CF29A")); }

	/** The MedXR typeface at a pixel size. */
	inline FSlateFontInfo Font(float Px, bool bBold)
	{
		FSlateFontInfo F = MedXRStyle::Font(bBold ? EMedXRTypeStyle::Heading : EMedXRTypeStyle::Body);
		F.Size = Px * MedXRStyle::PxToPoints;
		return F;
	}

	inline UTextBlock* Text(UWidgetTree& Tree, FName Name, float Px, bool bBold, const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Left, const FText& InText = FText::GetEmpty())
	{
		UTextBlock* T = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetFont(Font(Px, bBold));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetJustification(Justify);
		T->SetText(InText);
		return T;
	}

	inline void SetTextLook(UTextBlock* T, float Px, bool bBold, const FLinearColor& Color)
	{
		if (T)
		{
			T->SetFont(Font(Px, bBold));
			T->SetColorAndOpacity(FSlateColor(Color));
		}
	}

	inline FSlateBrush Rounded(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		return MedXRStyle::Rounded(Fill, Radius, Outline, OutlineWidth);
	}

	inline UBorder* Box(UWidgetTree& Tree, FName Name, const FLinearColor& Fill, float Radius, const FMargin& Padding,
		const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		UBorder* B = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		B->SetBrush(Rounded(Fill, Radius, Outline, OutlineWidth));
		B->SetPadding(Padding);
		return B;
	}

	/** A size box; W or H <= 0 leaves that axis free. */
	inline USizeBox* Sized(UWidgetTree& Tree, FName Name, float W, float H, UWidget* Child = nullptr)
	{
		USizeBox* S = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), Name);
		if (W > 0.f) S->SetWidthOverride(W);
		if (H > 0.f) S->SetHeightOverride(H);
		if (Child) S->AddChild(Child);
		return S;
	}

	inline UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, float LeftGap, bool bFill = false, EVerticalAlignment VAlign = VAlign_Fill)
	{
		UHorizontalBoxSlot* S = Box->AddChildToHorizontalBox(Child);
		S->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
		S->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		S->SetVerticalAlignment(VAlign);
		return S;
	}

	inline UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, float TopGap, bool bFill = false, EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Child);
		S->SetPadding(FMargin(0.f, TopGap, 0.f, 0.f));
		S->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		S->SetHorizontalAlignment(HAlign);
		return S;
	}

	/** Colour scaled in brightness, alpha kept. */
	inline FLinearColor Shade(const FLinearColor& C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, C.A); }

	/** A light-blue G5 button: lighter when hovered, darker when pressed, faded when disabled. */
	inline FButtonStyle ButtonStyle(const FLinearColor& Fill, const FLinearColor& Edge, float Radius)
	{
		FButtonStyle S;
		S.SetNormal(Rounded(Fill, Radius, Edge, 1.5f));
		S.SetHovered(Rounded(Shade(Fill, 1.3f), Radius, Edge, 2.f));
		S.SetPressed(Rounded(Shade(Fill, 0.65f), Radius, Edge, 2.f));
		S.SetDisabled(Rounded(Fill.CopyWithNewOpacity(0.35f), Radius, Edge.CopyWithNewOpacity(0.35f), 1.f));
		S.SetNormalPadding(FMargin(0.f));
		S.SetPressedPadding(FMargin(0.f));
		return S;
	}
}
