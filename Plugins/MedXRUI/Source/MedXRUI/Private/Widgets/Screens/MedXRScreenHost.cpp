#include "Widgets/Screens/MedXRScreenHost.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "CommonActivatableWidget.h"
#include "Components/SizeBox.h"
#include "MedXRUI.h"
#include "ViewModels/MedXRViewModel.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/Screens/MedXRHubScreen.h"
#include "Widgets/Screens/MedXRPauseScreen.h"

void UMedXRScreenHost::BuildDefaultTree(UWidgetTree& Tree)
{
	Stack = Tree.ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), TEXT("Screens"));
	Stack->SetTransitionDuration(TransitionDuration);
	HeightBox = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Height"));
	HeightBox->AddChild(Stack);
	Tree.RootWidget = HeightBox;
}

void UMedXRScreenHost::NativeConstruct()
{
	Super::NativeConstruct();
	if (Stack && !DisplayedChangedHandle.IsValid())
	{
		DisplayedChangedHandle = Stack->OnDisplayedWidgetChanged().AddUObject(this, &UMedXRScreenHost::HandleDisplayedWidgetChanged);
	}

	// The stack is live now: replay pushes requested earlier, then make sure the root exists underneath them.
	TArray<TSubclassOf<UMedXRScreen>> Classes = MoveTemp(PendingClasses);
	TArray<TObjectPtr<UMedXRViewModel>> ViewModels = MoveTemp(PendingViewModels);
	PendingClasses.Reset();
	PendingViewModels.Reset();
	EnsureRootScreen();
	for (int32 K = 0; K < Classes.Num(); ++K)
	{
		if (Classes[K] && Classes[K] != RootScreenClass)
		{
			PushScreen(Classes[K], ViewModels.IsValidIndex(K) ? ViewModels[K].Get() : nullptr);
		}
	}
	ForwardViewModelToRoot();
}

bool UMedXRScreenHost::IsStackLive() const
{
	return Stack && Stack->GetCachedWidget().IsValid();
}

void UMedXRScreenHost::NativeDestruct()
{
	if (Stack && DisplayedChangedHandle.IsValid())
	{
		Stack->OnDisplayedWidgetChanged().Remove(DisplayedChangedHandle);
	}
	DisplayedChangedHandle.Reset();
	Super::NativeDestruct();
}

void UMedXRScreenHost::NativeRefresh()
{
	// Runs on SetViewModel and on every field change of the host's viewmodel: cheap checks only.
	// Before construction this does nothing; NativeConstruct pushes the root with the then-current viewmodel.
	EnsureRootScreen();
	ForwardViewModelToRoot();
}

void UMedXRScreenHost::ForwardViewModelToRoot()
{
	UMedXRViewModel* HostViewModel = GetViewModel();
	UMedXRScreen* Root = GetRootScreen();
	if (HostViewModel && Root && Root->GetViewModel() != HostViewModel)
	{
		Root->SetViewModel(HostViewModel);
	}
}

void UMedXRScreenHost::EnsureRootScreen()
{
	if (!RootScreenClass || IsDesignTime() || !IsStackLive() || Stack->GetNumWidgets() > 0)
	{
		return;
	}
	PushScreen(RootScreenClass, GetViewModel());
}

UMedXRScreen* UMedXRScreenHost::PushScreen(TSubclassOf<UMedXRScreen> ScreenClass, UMedXRViewModel* InViewModel)
{
	if (!Stack || !ScreenClass)
	{
		UE_LOG(LogMedXRUI, Warning, TEXT("%s: PushScreen ignored (%s)."), *GetName(), Stack ? TEXT("no screen class") : TEXT("no stack"));
		return nullptr;
	}
	if (!IsStackLive())
	{
		// Added now, CommonUI would list the screen but never activate or show it.
		PendingClasses.Add(ScreenClass);
		PendingViewModels.Add(InViewModel);
		return nullptr;
	}

	return Stack->AddWidget<UMedXRScreen>(ScreenClass, [this, InViewModel](UMedXRScreen& Screen)
	{
		if (UMedXRHostedScreen* Hosted = Cast<UMedXRHostedScreen>(&Screen))
		{
			Hosted->Host = this;
		}
		if (InViewModel)
		{
			Screen.SetViewModel(InViewModel);
		}
	});
}

bool UMedXRScreenHost::PopScreen()
{
	if (!Stack || Stack->GetNumWidgets() <= 1)
	{
		return false;
	}
	if (UCommonActivatableWidget* Top = Stack->GetActiveWidget())
	{
		Stack->RemoveWidget(*Top);
		return true;
	}
	return false;
}

void UMedXRScreenHost::PopToRoot()
{
	while (PopScreen())
	{
	}
}

void UMedXRScreenHost::RemoveScreen(UMedXRScreen* Screen)
{
	if (Stack && Screen && Stack->GetWidgetList().Contains(Screen))
	{
		Stack->RemoveWidget(*Screen);
	}
}

UMedXRScreen* UMedXRScreenHost::GetActiveScreen() const
{
	return Stack ? Cast<UMedXRScreen>(Stack->GetActiveWidget()) : nullptr;
}

UMedXRScreen* UMedXRScreenHost::GetRootScreen() const
{
	if (!Stack)
	{
		return nullptr;
	}
	const TArray<UCommonActivatableWidget*>& List = Stack->GetWidgetList();
	return List.Num() > 0 ? Cast<UMedXRScreen>(List[0]) : nullptr;
}

int32 UMedXRScreenHost::GetNumScreens() const
{
	return Stack ? Stack->GetNumWidgets() : 0;
}

UMedXRScreenHost* UMedXRScreenHost::FindHost(const UObject* Widget)
{
	if (const UMedXRHostedScreen* Hosted = Cast<UMedXRHostedScreen>(Widget))
	{
		if (UMedXRScreenHost* Known = Hosted->Host.Get())
		{
			return Known;
		}
	}
	// The stack creates screens with the host's widget tree as outer.
	return Widget ? Widget->GetTypedOuter<UMedXRScreenHost>() : nullptr;
}

void UMedXRScreenHost::RatchetHeightTo(const UWidget* Widget)
{
	if (Widget && HeightBox && Widget->GetCachedWidget().IsValid())
	{
		const float Height = Widget->GetDesiredSize().Y;
		if (Height > HeightBox->GetMinDesiredHeight())
		{
			HeightBox->SetMinDesiredHeight(Height);
		}
	}
}

void UMedXRScreenHost::HandleDisplayedWidgetChanged(UCommonActivatableWidget* Widget)
{
	// Ratchet the host height to the tallest screen displayed so far.
	// 1) The outgoing screen has been laid out at its real size (e.g. the hub once its cards exist), so its cached
	//    desired size is the height the panel has been showing. Measuring only the incoming screen missed this:
	//    the root is often displayed before its Slate widget exists, or before its content is filled.
	if (UCommonActivatableWidget* Previous = LastDisplayed.Get(); Previous && Previous != Widget)
	{
		RatchetHeightTo(Previous);
	}
	// 2) The incoming screen, measured now, before it is first drawn (build its Slate widget if the stack has not yet).
	if (Widget && HeightBox)
	{
		Widget->TakeWidget(); // cached: the stack's own TakeWidget returns the same widget
		Widget->ForceLayoutPrepass();
		RatchetHeightTo(Widget);
	}
	LastDisplayed = Widget;
	OnActiveScreenChanged.Broadcast(Cast<UMedXRScreen>(Widget));
}

float UMedXRScreenHost::GetHeldHeight() const
{
	return HeightBox ? HeightBox->GetMinDesiredHeight() : 0.f;
}

// ---------------------------------------------------------------------------------------------------------------
UMedXRHubHost::UMedXRHubHost(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RootScreenClass = UMedXRHubScreen::StaticClass();
}

UMedXRPauseHost::UMedXRPauseHost(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RootScreenClass = UMedXRPauseScreen::StaticClass();
}

// ---------------------------------------------------------------------------------------------------------------
UMedXRScreenHost* UMedXRHostedScreen::GetHost() const
{
	return UMedXRScreenHost::FindHost(this);
}

UMedXRScreen* UMedXRHostedScreen::PushOnHost(TSubclassOf<UMedXRScreen> ScreenClass, UMedXRViewModel* InViewModel)
{
	UMedXRScreenHost* MyHost = GetHost();
	return MyHost ? MyHost->PushScreen(ScreenClass, InViewModel) : nullptr;
}

void UMedXRHostedScreen::PopSelf()
{
	UMedXRAudioSubsystem::Play(this, MedXRCue::UIBack);
	if (UMedXRScreenHost* MyHost = GetHost())
	{
		MyHost->RemoveScreen(this);
	}
	else
	{
		DeactivateWidget();
	}
}
