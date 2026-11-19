#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "ViewModels/MedXRViewModel.h"

/**
 * Shared plumbing for UMedXRView and UMedXRScreen: one delegate on every field-notify field of a viewmodel.
 * Owns: nothing. The widget keeps the viewmodel pointer and decides when to bind.
 * Must not: be used outside the Widgets folder; widgets go through SetViewModel.
 * Threading: game thread only.
 */
namespace MedXRViewModelBinding
{
	/**
	 * Binds Handler to every field of ViewModel (including inherited fields).
	 * Removes all of Owner's earlier delegates on ViewModel first, so calling it twice never double-binds.
	 */
	inline void Bind(UMedXRViewModel& ViewModel, const UObject& Owner, const INotifyFieldValueChanged::FFieldValueChangedDelegate& Handler)
	{
		ViewModel.RemoveAllFieldValueChangedDelegates(&Owner);
		ViewModel.GetFieldNotificationDescriptor().ForEachField(ViewModel.GetClass(), [&ViewModel, &Handler](UE::FieldNotification::FFieldId FieldId)
		{
			ViewModel.AddFieldValueChangedDelegate(FieldId, Handler);
			return true;
		});
	}

	/** Removes every delegate Owner has on ViewModel. Safe with a null viewmodel. */
	inline void Unbind(UMedXRViewModel* ViewModel, const UObject& Owner)
	{
		if (ViewModel)
		{
			ViewModel->RemoveAllFieldValueChangedDelegates(&Owner);
		}
	}

	/**
	 * Hands the viewmodel to the widget's MVVM view, if the Widget Blueprint declared one, so bindings authored
	 * in the WBP's View Bindings panel run against the same instance. Returns false when there is no MVVM view
	 * or it has no viewmodel slot of a matching class.
	 */
	inline bool PushToMVVMView(UUserWidget& Widget, UMedXRViewModel* ViewModel)
	{
		if (!ViewModel)
		{
			return false;
		}
		UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(&Widget);
		return View && View->SetViewModelByClass(ViewModel);
	}
}
