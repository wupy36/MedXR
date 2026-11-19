#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Style/MedXRStyle.h"
#include "Style/MedXRVectorArt.h"
#include "Widgets/MedXRButton.h"

class UCommonBorder;
class UCommonBorderStyle;
class UHorizontalBox;
class UHorizontalBoxSlot;
class UMedXRIcon;
class UMedXRText;
class USizeBox;
class UVerticalBox;
class UVerticalBoxSlot;
class UWidget;
class UWidgetTree;

/** Small builders shared by the screens' C++ default trees. Every value comes from the tokens. */
namespace MedXRScreenParts
{
	MEDXRUI_API UMedXRText* MakeText(UWidgetTree& Tree, FName Name, EMedXRTypeStyle Style, const FText& Text = FText::GetEmpty());

	/** Text in ink-muted (subtitles, hints, captions). */
	MEDXRUI_API UMedXRText* MakeMutedText(UWidgetTree& Tree, FName Name, EMedXRTypeStyle Style, const FText& Text = FText::GetEmpty());

	MEDXRUI_API UMedXRIcon* MakeIcon(UWidgetTree& Tree, FName Name, EMedXRIcon Icon, float SizePx, EMedXRColor Color);

	MEDXRUI_API UMedXRButton* MakeButton(UWidgetTree& Tree, FName Name, EMedXRButtonVariant Variant, const FText& Label, EMedXRIcon Icon = EMedXRIcon::None);

	MEDXRUI_API UCommonBorder* MakeBorder(UWidgetTree& Tree, FName Name, TSubclassOf<UCommonBorderStyle> Style, const FMargin& Padding);

	/** A size box with a fixed width around Content (panel widths: hub 1104, pause 520). */
	MEDXRUI_API USizeBox* MakeFixedWidth(UWidgetTree& Tree, FName Name, float WidthPx, UWidget* Content);

	/** Adds Child to Box with TopGapPx above it (0 for the first row). */
	MEDXRUI_API UVerticalBoxSlot* AddRow(UVerticalBox& Box, UWidget* Child, float TopGapPx, EHorizontalAlignment HAlign = HAlign_Fill);

	/** Adds Child to Box with LeftGapPx before it. bFill takes the remaining width. */
	MEDXRUI_API UHorizontalBoxSlot* AddColumn(UHorizontalBox& Box, UWidget* Child, float LeftGapPx, EVerticalAlignment VAlign = VAlign_Center, bool bFill = false);
}
