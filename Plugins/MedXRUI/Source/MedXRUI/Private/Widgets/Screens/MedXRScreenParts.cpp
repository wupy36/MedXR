#include "Widgets/Screens/MedXRScreenParts.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Style/MedXRTokens.h"
#include "Widgets/MedXRIcon.h"
#include "Widgets/MedXRText.h"

namespace MedXRScreenParts
{
	UMedXRText* MakeText(UWidgetTree& Tree, FName Name, EMedXRTypeStyle Style, const FText& Text)
	{
		UMedXRText* Widget = Tree.ConstructWidget<UMedXRText>(UMedXRText::StaticClass(), Name);
		Widget->SetTypeStyle(Style);
		Widget->SetText(Text);
		return Widget;
	}

	UMedXRText* MakeMutedText(UWidgetTree& Tree, FName Name, EMedXRTypeStyle Style, const FText& Text)
	{
		UMedXRText* Widget = MakeText(Tree, Name, Style, Text);
		Widget->SetColorToken(EMedXRColor::InkMuted);
		return Widget;
	}

	UMedXRIcon* MakeIcon(UWidgetTree& Tree, FName Name, EMedXRIcon Icon, float SizePx, EMedXRColor Color)
	{
		UMedXRIcon* Widget = Tree.ConstructWidget<UMedXRIcon>(UMedXRIcon::StaticClass(), Name);
		Widget->SetIcon(Icon);
		Widget->SetSize(FVector2D(SizePx, SizePx));
		Widget->SetColorToken(Color);
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Widget;
	}

	UMedXRButton* MakeButton(UWidgetTree& Tree, FName Name, EMedXRButtonVariant Variant, const FText& Label, EMedXRIcon Icon)
	{
		UMedXRButton* Button = Tree.ConstructWidget<UMedXRButton>(UMedXRButton::StaticClass(), Name);
		Button->SetVariant(Variant);
		Button->SetLabel(Label);
		Button->SetIcon(Icon);
		return Button;
	}

	UCommonBorder* MakeBorder(UWidgetTree& Tree, FName Name, TSubclassOf<UCommonBorderStyle> Style, const FMargin& Padding)
	{
		UCommonBorder* Border = Tree.ConstructWidget<UCommonBorder>(UCommonBorder::StaticClass(), Name);
		Border->SetStyle(Style);
		Border->SetPadding(Padding);
		return Border;
	}

	USizeBox* MakeFixedWidth(UWidgetTree& Tree, FName Name, float WidthPx, UWidget* Content)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), Name);
		Box->SetWidthOverride(WidthPx);
		if (Content)
		{
			Box->AddChild(Content);
		}
		return Box;
	}

	UVerticalBoxSlot* AddRow(UVerticalBox& Box, UWidget* Child, float TopGapPx, EHorizontalAlignment HAlign)
	{
		UVerticalBoxSlot* Slot = Box.AddChildToVerticalBox(Child);
		if (Slot)
		{
			Slot->SetPadding(FMargin(0.f, TopGapPx, 0.f, 0.f));
			Slot->SetHorizontalAlignment(HAlign);
		}
		return Slot;
	}

	UHorizontalBoxSlot* AddColumn(UHorizontalBox& Box, UWidget* Child, float LeftGapPx, EVerticalAlignment VAlign, bool bFill)
	{
		UHorizontalBoxSlot* Slot = Box.AddChildToHorizontalBox(Child);
		if (Slot)
		{
			Slot->SetPadding(FMargin(LeftGapPx, 0.f, 0.f, 0.f));
			Slot->SetVerticalAlignment(VAlign);
			Slot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		}
		return Slot;
	}
}
