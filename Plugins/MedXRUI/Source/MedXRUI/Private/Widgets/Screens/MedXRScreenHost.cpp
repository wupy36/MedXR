#include "Widgets/Screens/MedXRScreenHost.h"

#include "Blueprint/WidgetTree.h"
#include "CommonActivatableWidget.h"
#include "MedXRUI.h"
#include "ViewModels/MedXRViewModel.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/Screens/MedXRHubScreen.h"
#include "Widgets/Screens/MedXRPauseScreen.h"

void UMedXRScreenHost::BuildDefaultTree(UWidgetTree& Tree)
{
	Stack = Tree.ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), TEXT("Screens"));
	Stack->SetTransitionDuration(TransitionDuration);
	Tree.RootWidget = Stack;
}

void UMedXRScreenHost::NativeConstruct()
{
	Super::NativeConstruct();
	if (Stack && !DisplayedChangedHandle.IsValid())
	{
		DisplayedChangedHandle = Stack->OnDisplayedWidgetChanged().AddUObject(this, &UMedXRScreenHost::HandleDisplayedWidgetChanged);
	}
	EnsureRootScreen();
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
	EnsureRootScreen();

	UMedXRViewModel* HostViewModel = GetViewModel();
	UMedXRScreen* Root = GetRootScreen();
	if (HostViewModel && Root && Root->GetViewModel() != HostViewModel)
	{
		Root->SetViewModel(HostViewModel);
	}
}

void UMedXRScreenHost::EnsureRootScreen()
{
	if (!Stack || !RootScreenClass || IsDesignTime() || Stack->GetNumWidgets() > 0)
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

void UMedXRScreenHost::HandleDisplayedWidgetChanged(UCommonActivatableWidget* Widget)
{
	OnActiveScreenChanged.Broadcast(Cast<UMedXRScreen>(Widget));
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
	if (UMedXRScreenHost* MyHost = GetHost())
	{
		MyHost->RemoveScreen(this);
	}
	else
	{
		DeactivateWidget();
	}
}
