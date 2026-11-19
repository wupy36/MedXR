#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FieldNotificationId.h"
#include "MedXRScreen.generated.h"

class UMedXRViewModel;
class UWidgetTree;

/**
 * Base for every MedXR screen (Hub, Settings, Pause, Vent): a CommonUI activatable widget, pushed onto a
 * UCommonActivatableWidgetStack, driven by one viewmodel. Same viewmodel and tree contract as UMedXRView
 * (keep the two in step; the shared plumbing is Private/Widgets/MedXRViewModelBinding.h).
 *
 * Viewmodel:
 *  - SetViewModel binds one delegate to every field-notify field of the viewmodel. Any change calls Refresh(), and
 *    SetViewModel calls Refresh() once immediately. Refresh() runs NativeRefresh() (C++) then the "On Refresh"
 *    Blueprint event. Refresh may run with a null viewmodel: clear or hide the widgets then.
 *  - The viewmodel is also handed to the Widget Blueprint's MVVM view (UMVVMView::SetViewModelByClass), so a WBP
 *    subclass can add its own View Bindings against the same instance.
 *  - Alternatively set ViewModelClass: if no viewmodel was given by construct time, the widget creates and owns one,
 *    initialises it with itself as context and deinitialises it on destruct.
 *  - NativeDestruct unbinds. An externally set viewmodel is kept and rebound on the next construct
 *    (activatable stacks and lists remove and re-add the same widget instance).
 *
 * Widget tree:
 *  - Initialize() calls BuildDefaultTree() after Super::Initialize(), only when WidgetTree->RootWidget is null, so a
 *    Widget Blueprint subclass that authored its own tree wins.
 *  - UCommonButtonBase subclasses cannot use this pattern: CommonButtonBase::Initialize wraps the existing root in its
 *    internal button, so a button must create WidgetTree itself (if null) and build its tree BEFORE Super::Initialize().
 *
 * Owns: the binding to its viewmodel; the viewmodel itself only when created from ViewModelClass.
 * Must not: write to the viewmodel except through its commands; hold game state.
 * Threading: game thread only.
 */
UCLASS(Abstract, ClassGroup = "MedXR")
class MEDXRUI_API UMedXRScreen : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	/** Unbinds from the previous viewmodel (deinitialising it if this widget owned it), binds to the new one and refreshes. Null clears. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Screen")
	void SetViewModel(UMedXRViewModel* InViewModel);

	UFUNCTION(BlueprintPure, Category = "MedXR|Screen")
	UMedXRViewModel* GetViewModel() const { return ViewModel; }

	template <typename T>
	T* GetViewModelAs() const { return Cast<T>(ViewModel); }

	/** Re-reads the whole viewmodel into the widgets. Called on every field change; call it yourself after changing non-viewmodel inputs. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Screen")
	void Refresh();

	//~ Begin UUserWidget interface
	virtual bool Initialize() override;
	//~ End UUserWidget interface

protected:
	/** Viewmodel created and owned by this widget when none was set before construct. Leave empty when the owner supplies one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Screen")
	TSubclassOf<UMedXRViewModel> ViewModelClass;

	/**
	 * Builds the C++ default tree into Tree and sets Tree.RootWidget. Only called when no tree was authored.
	 * Runs AFTER Super::Initialize(), i.e. after NativeOnInitialized(): cache child pointers here, not in
	 * NativeOnInitialized() (they are still null there).
	 */
	virtual void BuildDefaultTree(UWidgetTree& Tree) {}

	/** C++ half of Refresh. Runs before the Blueprint event. */
	virtual void NativeRefresh() {}

	/** Blueprint half of Refresh. Runs after NativeRefresh. */
	UFUNCTION(BlueprintImplementableEvent, Category = "MedXR|Screen", meta = (DisplayName = "On Refresh"))
	void BP_OnRefresh();

	//~ Begin UUserWidget interface
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget interface

private:
	void BindViewModel();
	void UnbindViewModel();
	/** Unbinds, deinitialises an owned viewmodel and clears the pointer. Does not refresh. */
	void ReleaseViewModel();
	void HandleViewModelFieldChanged(UObject* Source, UE::FieldNotification::FFieldId FieldId);

	UPROPERTY(Transient)
	TObjectPtr<UMedXRViewModel> ViewModel;

	/** ViewModel was created from ViewModelClass and must be deinitialised by this widget. */
	bool bOwnsViewModel = false;
	bool bBound = false;
};
