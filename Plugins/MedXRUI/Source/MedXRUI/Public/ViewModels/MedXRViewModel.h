#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "MedXRViewModel.generated.h"

/**
 * Accessors for a FieldNotify property: Get##Name() and Set##Name() that notifies bound views on change.
 * The UPROPERTY itself must still be declared by hand (UHT does not expand macros).
 */
#define MEDXR_VM_FIELD(Type, Name) \
	public: \
	const Type& Get##Name() const { return Name; } \
	void Set##Name(const Type& In##Name) { UE_MVVM_SET_PROPERTY_VALUE(Name, In##Name); }

/**
 * Base for every MedXR viewmodel.
 * Owns: view state (text, numbers, enums) derived from a model, and the commands the view may invoke.
 * Must not: reference widgets. Views bind to field notifications; viewmodels never call into a view.
 * Threading: game thread only.
 */
UCLASS(Abstract)
class MEDXRUI_API UMedXRViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/** Called by whoever owns the viewmodel (a world panel, a station) once it is created. Context gives the world. */
	virtual void InitializeViewModel(UObject* Context) { WorldContext = Context; }

	/** Called before the owner drops the viewmodel: unbind from models and stop timers. */
	virtual void DeinitializeViewModel() {}

	virtual UWorld* GetWorld() const override;

protected:
	TWeakObjectPtr<UObject> WorldContext;
};
