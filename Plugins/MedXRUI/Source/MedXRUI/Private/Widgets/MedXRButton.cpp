#include "Widgets/MedXRButton.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Style/MedXRButtonStyles.h"
#include "Style/MedXRTextStyles.h"
#include "Style/MedXRTokens.h"
#include "Widgets/MedXRIcon.h"
#include "Widgets/MedXRText.h"

UMedXRButton::UMedXRButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Style = StyleForVariant(Variant); // the style carries the 64 px minimum target size
	// Click on press: an XR ray drifts while the trigger is squeezed, and a release-click would miss the button.
	ClickMethod = EButtonClickMethod::MouseDown;
}

TSubclassOf<UCommonButtonStyle> UMedXRButton::StyleForVariant(EMedXRButtonVariant InVariant)
{
	switch (InVariant)
	{
	case EMedXRButtonVariant::Primary: return UMedXRButtonStyle_Primary::StaticClass();
	case EMedXRButtonVariant::Danger:  return UMedXRButtonStyle_Danger::StaticClass();
	case EMedXRButtonVariant::Segment: return UMedXRButtonStyle_Segment::StaticClass();
	default:                           return UMedXRButtonStyle_Secondary::StaticClass();
	}
}

bool UMedXRButton::Initialize()
{
	// CommonButtonBase wraps WidgetTree->RootWidget inside its internal button during Initialize,
	// so a native-only button must have its tree before Super::Initialize runs.
	if (!IsTemplate())
	{
		if (!WidgetTree)
		{
			WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
		}
		if (!WidgetTree->RootWidget)
		{
			BuildDefaultTree();
		}
	}
	return Super::Initialize();
}

void UMedXRButton::BuildDefaultTree()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	WidgetTree->RootWidget = Row;

	IconWidget = WidgetTree->ConstructWidget<UMedXRIcon>(UMedXRIcon::StaticClass(), TEXT("Icon"));
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(IconWidget))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, MedXRTokens::Space::Space2, 0.f));
	}

	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Lines))
	{
		S->SetVerticalAlignment(VAlign_Center);
	}

	LabelText = WidgetTree->ConstructWidget<UMedXRText>(UMedXRText::StaticClass(), TEXT("Label"));
	LabelText->SetTypeStyle(EMedXRTypeStyle::Label);
	Lines->AddChildToVerticalBox(LabelText)->SetHorizontalAlignment(HAlign_Center);

	HintText = WidgetTree->ConstructWidget<UMedXRText>(UMedXRText::StaticClass(), TEXT("Hint"));
	HintText->SetTypeStyle(EMedXRTypeStyle::Caption);
	Lines->AddChildToVerticalBox(HintText)->SetHorizontalAlignment(HAlign_Center);
}

void UMedXRButton::SynchronizeProperties()
{
	// Variant is the designer-facing choice; keep the CommonUI style in step with it.
	Style = StyleForVariant(Variant);
	SetIsSelectable(Variant == EMedXRButtonVariant::Segment);
	Super::SynchronizeProperties();
	ApplyContent();
	ApplyTextStyle();
}

void UMedXRButton::NativeOnCurrentTextStyleChanged()
{
	Super::NativeOnCurrentTextStyleChanged();
	ApplyTextStyle();
}

void UMedXRButton::ApplyContent()
{
	if (LabelText)
	{
		LabelText->SetText(Label);
	}
	if (HintText)
	{
		HintText->SetText(Hint);
		HintText->SetVisibility(Hint.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (IconWidget)
	{
		IconWidget->SetIcon(Icon);
		IconWidget->SetVisibility(Icon == EMedXRIcon::None ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UMedXRButton::ApplyTextStyle()
{
	// Every element follows the colour of the state's text style (ink, surface-000 on accents, ink-muted disabled).
	const TSubclassOf<UCommonTextStyle> StyleClass = GetCurrentTextStyleClass();
	FLinearColor TextColor = MedXRStyle::Color(EMedXRColor::Ink);
	if (StyleClass)
	{
		GetDefault<UCommonTextStyle>(StyleClass)->GetColor(TextColor);
	}
	const bool bSegment = Variant == EMedXRButtonVariant::Segment;
	if (LabelText)
	{
		LabelText->SetStyleClass(StyleClass);
		LabelText->SetCaps(!bSegment); // .mx-btn is upper-case, .mx-seg-name is not
		if (UVerticalBoxSlot* S = Cast<UVerticalBoxSlot>(LabelText->Slot))
		{
			S->SetHorizontalAlignment(bSegment ? HAlign_Left : HAlign_Center);
		}
	}
	if (HintText)
	{
		// Segment hints are ink-muted, and surface-000 on the selected (teal) option.
		HintText->SetOverrideColor(bSegment && !GetSelected() && GetIsEnabled() ? MedXRStyle::Color(EMedXRColor::InkMuted) : TextColor);
		if (UVerticalBoxSlot* S = Cast<UVerticalBoxSlot>(HintText->Slot))
		{
			S->SetHorizontalAlignment(bSegment ? HAlign_Left : HAlign_Center);
		}
	}
	if (IconWidget)
	{
		IconWidget->SetColor(TextColor);
	}
}

void UMedXRButton::SetLabel(const FText& InLabel)
{
	Label = InLabel;
	ApplyContent();
}

void UMedXRButton::SetHint(const FText& InHint)
{
	Hint = InHint;
	ApplyContent();
}

void UMedXRButton::SetIcon(EMedXRIcon InIcon)
{
	Icon = InIcon;
	ApplyContent();
}

void UMedXRButton::SetVariant(EMedXRButtonVariant InVariant)
{
	Variant = InVariant;
	SetStyle(StyleForVariant(Variant));
	SetIsSelectable(Variant == EMedXRButtonVariant::Segment);
	ApplyTextStyle();
}
