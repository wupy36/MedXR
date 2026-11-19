#include "Widgets/MedXRView.h"

#include "Blueprint/WidgetTree.h"
#include "MedXRViewModelBinding.h"
#include "ViewModels/MedXRViewModel.h"

bool UMedXRView::Initialize()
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

void UMedXRView::SetViewModel(UMedXRViewModel* InViewModel)
{
	if (InViewModel != ViewModel)
	{
		ReleaseViewModel();
		ViewModel = InViewModel;
	}
	BindViewModel();
	Refresh();
}

void UMedXRView::Refresh()
{
	NativeRefresh();
	BP_OnRefresh();
}

void UMedXRView::NativeConstruct()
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

void UMedXRView::NativeDestruct()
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

void UMedXRView::BindViewModel()
{
	if (!ViewModel)
	{
		bBound = false;
		return;
	}
	MedXRViewModelBinding::Bind(*ViewModel, *this,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &UMedXRView::HandleViewModelFieldChanged));
	MedXRViewModelBinding::PushToMVVMView(*this, ViewModel);
	bBound = true;
}

void UMedXRView::UnbindViewModel()
{
	MedXRViewModelBinding::Unbind(ViewModel, *this);
	bBound = false;
}

void UMedXRView::ReleaseViewModel()
{
	UnbindViewModel();
	if (bOwnsViewModel && ViewModel)
	{
		ViewModel->DeinitializeViewModel();
	}
	ViewModel = nullptr;
	bOwnsViewModel = false;
}

void UMedXRView::HandleViewModelFieldChanged(UObject* Source, UE::FieldNotification::FFieldId FieldId)
{
	Refresh();
}
