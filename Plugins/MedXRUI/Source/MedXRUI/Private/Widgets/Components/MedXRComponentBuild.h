#pragma once

// Helpers for building component widget trees in C++. Private to MedXRUI.

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Style/MedXRStyle.h"
#include "Widgets/MedXRIcon.h"
#include "Widgets/MedXRText.h"

namespace MedXRBuild
{
	template <typename T>
	T* Make(UWidgetTree& Tree, FName Name)
	{
		return Tree.ConstructWidget<T>(T::StaticClass(), Name);
	}

	inline UMedXRText* Text(UWidgetTree& Tree, FName Name, EMedXRTypeStyle Style, bool bWrap = false)
	{
		UMedXRText* T = Make<UMedXRText>(Tree, Name);
		T->SetTypeStyle(Style);
		T->SetAutoWrapText(bWrap);
		T->SetVisibility(ESlateVisibility::HitTestInvisible);
		return T;
	}

	inline UMedXRIcon* Icon(UWidgetTree& Tree, FName Name, EMedXRIcon InIcon, float Size, EMedXRColor Color)
	{
		UMedXRIcon* I = Make<UMedXRIcon>(Tree, Name);
		I->SetIcon(InIcon);
		I->SetSize(FVector2D(Size, Size));
		I->SetColorToken(Color);
		I->SetVisibility(ESlateVisibility::HitTestInvisible);
		return I;
	}

	/** Adds to a vertical box with a CSS-style gap above (0 for the first child). */
	inline UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, float GapAbove = 0.f, EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Child);
		S->SetPadding(FMargin(0.f, GapAbove, 0.f, 0.f));
		S->SetHorizontalAlignment(HAlign);
		return S;
	}

	/** Adds to a horizontal box with a gap to the left (0 for the first child). */
	inline UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, float GapLeft = 0.f, EVerticalAlignment VAlign = VAlign_Center)
	{
		UHorizontalBoxSlot* S = Box->AddChildToHorizontalBox(Child);
		S->SetPadding(FMargin(GapLeft, 0.f, 0.f, 0.f));
		S->SetVerticalAlignment(VAlign);
		return S;
	}

	inline void Show(UWidget* W, bool bShow, ESlateVisibility Shown = ESlateVisibility::SelfHitTestInvisible)
	{
		if (W)
		{
			W->SetVisibility(bShow ? Shown : ESlateVisibility::Collapsed);
		}
	}
}
