#include "Widgets/MedXRScreen.h"

#include "Blueprint/WidgetTree.h"
#include "MedXRViewModelBinding.h"
#include "ViewModels/MedXRViewModel.h"

bool UMedXRScreen::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		BuildDefaultTree(*WidgetTree);
	}
	return true;
}

void UMedXRScreen::SetViewModel(UMedXRViewModel* InViewModel)
{
	if (InViewModel != ViewModel)
	{
		ReleaseViewModel();
		ViewModel = InViewModel;
	}
	BindViewModel();
	Refresh();
}

void UMedXRScreen::Refresh()
{
	NativeRefresh();
	BP_OnRefresh();
}

void UMedXRScreen::NativeConstruct()
{
	Super::NativeConstruct();

	if (!ViewModel && ViewModelClass && !IsDesignTime())
	{
		ViewModel = NewObject<UMedXRViewModel>(this, ViewModelClass);
		bOwnsViewModel = true;
		ViewModel->InitializeViewModel(this);
	}
	if (ViewModel && !bBound)
	{
		BindViewModel();
		Refresh();
	}
}

void UMedXRScreen::NativeDestruct()
{
	if (bOwnsViewModel)
	{
		ReleaseViewModel();
	}
	else
	{
		UnbindViewModel();
	}
	Super::NativeDestruct();
}

void UMedXRScreen::BindViewModel()
{
	if (!ViewModel)
	{
		bBound = false;
		return;
	}
	MedXRViewModelBinding::Bind(*ViewModel, *this,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &UMedXRScreen::HandleViewModelFieldChanged));
	MedXRViewModelBinding::PushToMVVMView(*this, ViewModel);
	bBound = true;
}

void UMedXRScreen::UnbindViewModel()
{
	MedXRViewModelBinding::Unbind(ViewModel, *this);
	bBound = false;
}

void UMedXRScreen::ReleaseViewModel()
{
	UnbindViewModel();
	if (bOwnsViewModel && ViewModel)
	{
		ViewModel->DeinitializeViewModel();
	}
	ViewModel = nullptr;
	bOwnsViewModel = false;
}

void UMedXRScreen::HandleViewModelFieldChanged(UObject* Source, UE::FieldNotification::FFieldId FieldId)
{
	Refresh();
}
