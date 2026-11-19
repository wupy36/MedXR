#include "Widgets/Screens/MedXRHubScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonBorder.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Style/MedXRBorderStyles.h"
#include "Style/MedXRTokens.h"
#include "ViewModels/MedXRHubViewModels.h"
#include "Widgets/Components/MedXRModuleCard.h"
#include "Widgets/Components/MedXRSegmentedControl.h"
#include "Widgets/MedXRButton.h"
#include "Widgets/MedXRIcon.h"
#include "Widgets/MedXRText.h"
#include "Widgets/Screens/MedXRScreenParts.h"
#include "Widgets/Screens/MedXRSettingsScreen.h"

#define LOCTEXT_NAMESPACE "MedXRHubScreen"

using namespace MedXRScreenParts;

namespace
{
	/** .mx-hub-user / .mx-hub-foot icons. */
	constexpr float HubIconPx = 20.f;
}

UMedXRHubScreen::UMedXRHubScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ViewModelClass = UMedXRHubViewModel::StaticClass();
	SettingsScreenClass = UMedXRSettingsScreen::StaticClass();
}

void UMedXRHubScreen::BuildDefaultTree(UWidgetTree& Tree)
{
	using namespace MedXRTokens::Space;

	UCommonBorder* Panel = MakeBorder(Tree, TEXT("Panel"), UMedXRBorderStyle_PanelPlain::StaticClass(), FMargin(Space8));
	Tree.RootWidget = MakeFixedWidth(Tree, TEXT("Width"), WidthPx, Panel);

	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// --- Header: title block left, tools right (.mx-hub-head, align top).
	UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Head"));
	AddRow(*Column, Head, 0.f);

	UVerticalBox* TitleBlock = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TitleBlock"));
	AddColumn(*Head, TitleBlock, 0.f, VAlign_Top, /*bFill*/ true);
	TitleText = MakeText(Tree, TEXT("Title"), EMedXRTypeStyle::Display);
	AddRow(*TitleBlock, TitleText, 0.f);
	SubtitleText = MakeMutedText(Tree, TEXT("Subtitle"), EMedXRTypeStyle::Body);
	AddRow(*TitleBlock, SubtitleText, Space2);

	UHorizontalBox* Tools = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Tools"));
	AddColumn(*Head, Tools, Space6, VAlign_Top);
	AddColumn(*Tools, MakeIcon(Tree, TEXT("UserIcon"), EMedXRIcon::User, HubIconPx, EMedXRColor::InkMuted), 0.f);
	// .mx-hub-user: 18 px regular muted = Label metrics, regular face, no caps.
	UserText = MakeMutedText(Tree, TEXT("User"), EMedXRTypeStyle::Label);
	UserText->SetCaps(false);
	UserText->SetTypeface(TEXT("Regular"));
	AddColumn(*Tools, UserText, Space2);
	SettingsButton = MakeButton(Tree, TEXT("Settings"), EMedXRButtonVariant::Secondary, FText::GetEmpty(), EMedXRIcon::Gear);
	SettingsButton->SetToolTipText(LOCTEXT("Settings", "Settings"));
	SettingsButton->OnClicked().AddUObject(this, &UMedXRHubScreen::HandleSettingsClicked);
	AddColumn(*Tools, SettingsButton, Space4);

	// --- Mode switch (.mx-seg, align-self: flex-start).
	ModeControl = Tree.ConstructWidget<UMedXRSegmentedControl>(UMedXRSegmentedControl::StaticClass(), TEXT("Mode"));
	ModeControl->SetOptions(UMedXRSegmentedControl::TrainingModeOptions());
	ModeControl->OnSelectionChanged.AddDynamic(this, &UMedXRHubScreen::HandleModeChanged);
	AddRow(*Column, ModeControl, Space6, HAlign_Left);

	// --- Cards (.mx-hub-cards: 24 px gap, 8 px padding-top as headroom for the 8 px lift).
	CardRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Cards"));
	AddRow(*Column, CardRow, Space6 + Space2, HAlign_Left);
	LoadingText = MakeMutedText(Tree, TEXT("Loading"), EMedXRTypeStyle::Body, LOCTEXT("Loading", "Loading modules…"));
	AddRow(*Column, LoadingText, Space6 + Space2, HAlign_Left);

	// --- Footer hint (.mx-hub-foot).
	UHorizontalBox* Foot = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Foot"));
	AddRow(*Column, Foot, Space6);
	AddColumn(*Foot, MakeIcon(Tree, TEXT("HandIcon"), EMedXRIcon::Hand, HubIconPx, EMedXRColor::InkMuted), 0.f);
	FooterText = MakeMutedText(Tree, TEXT("Footer"), EMedXRTypeStyle::Caption);
	AddColumn(*Foot, FooterText, Space2, VAlign_Center, /*bFill*/ true);
}

void UMedXRHubScreen::NativeRefresh()
{
	const UMedXRHubViewModel* VM = GetViewModelAs<UMedXRHubViewModel>();

	if (TitleText)
	{
		TitleText->SetText(VM ? VM->GetTitle() : FText::GetEmpty());
	}
	if (SubtitleText)
	{
		SubtitleText->SetText(VM ? VM->GetSubtitle() : FText::GetEmpty());
	}
	if (UserText)
	{
		UserText->SetText(VM ? VM->GetUserName() : FText::GetEmpty());
	}
	if (FooterText)
	{
		FooterText->SetText(VM ? VM->GetFooterHint() : FText::GetEmpty());
	}
	if (ModeControl)
	{
		ModeControl->SetSelectedIndex(static_cast<int32>(VM ? VM->GetMode() : EMedXRTrainingMode::Learn));
		ModeControl->SetIsEnabled(VM != nullptr);
	}
	if (SettingsButton)
	{
		SettingsButton->SetVisibility(GetHost() && SettingsScreenClass ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	static const TArray<TObjectPtr<UMedXRModuleCardViewModel>> NoCards;
	const TArray<TObjectPtr<UMedXRModuleCardViewModel>>& Cards = VM ? VM->GetCards() : NoCards;
	if (Cards != BuiltCards)
	{
		RebuildCards(Cards);
	}
	if (LoadingText)
	{
		LoadingText->SetVisibility(VM && VM->GetbLoading() && Cards.Num() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMedXRHubScreen::RebuildCards(const TArray<TObjectPtr<UMedXRModuleCardViewModel>>& Cards)
{
	BuiltCards = Cards;
	if (!CardRow || !WidgetTree)
	{
		return;
	}

	for (UWidget* Old : CardRow->GetAllChildren())
	{
		if (UMedXRModuleCard* OldCard = Cast<UMedXRModuleCard>(Old))
		{
			OldCard->SetViewModel(nullptr); // unbind before the widget goes
		}
	}
	CardRow->ClearChildren();

	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		if (!Cards[i])
		{
			continue;
		}
		UMedXRModuleCard* Card = WidgetTree->ConstructWidget<UMedXRModuleCard>(UMedXRModuleCard::StaticClass());
		// The hub is drawn at desired size on a world panel: selecting a card must not resize (re-centre) the panel.
		Card->SetReserveActionSpace(true);
		Card->SetViewModel(Cards[i]);
		AddColumn(*CardRow, Card, CardRow->GetChildrenCount() == 0 ? 0.f : MedXRTokens::Space::Space6, VAlign_Top);
	}
	CardRow->SetVisibility(CardRow->GetChildrenCount() > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UMedXRHubScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	// Coming back from Settings (or the host appearing after the first refresh) can change the gear's visibility.
	Refresh();
}

UWidget* UMedXRHubScreen::NativeGetDesiredFocusTarget() const
{
	return ModeControl;
}

void UMedXRHubScreen::OpenSettings()
{
	UMedXRScreenHost* MyHost = GetHost();
	if (!MyHost || !SettingsScreenClass)
	{
		return;
	}
	if (SettingsViewModel)
	{
		SettingsViewModel->DeinitializeViewModel();
	}
	SettingsViewModel = NewObject<UMedXRSettingsViewModel>(MyHost);
	SettingsViewModel->InitializeViewModel(MyHost);
	MyHost->PushScreen(SettingsScreenClass, SettingsViewModel);
}

void UMedXRHubScreen::NativeDestruct()
{
	// Not while Settings is merely covering the hub: activatable stacks keep lower screens constructed.
	if (SettingsViewModel)
	{
		SettingsViewModel->DeinitializeViewModel();
		SettingsViewModel = nullptr;
	}
	Super::NativeDestruct();
}

void UMedXRHubScreen::HandleModeChanged(int32 Index)
{
	if (UMedXRHubViewModel* VM = GetViewModelAs<UMedXRHubViewModel>())
	{
		VM->SelectMode(static_cast<EMedXRTrainingMode>(FMath::Clamp(Index, 0, static_cast<int32>(EMedXRTrainingMode::Assess))));
	}
}

void UMedXRHubScreen::HandleSettingsClicked()
{
	OpenSettings();
}

#undef LOCTEXT_NAMESPACE
