#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRScreen.h"
#include "Widgets/MedXRView.h"
#include "MedXRScreenHost.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UMedXRScreenHost;
class UMedXRViewModel;
class USizeBox;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMedXRActiveScreenChanged, UMedXRScreen* /*NewActiveScreen*/);

/**
 * The widget an AMedXRWorldPanel shows when it hosts screens: one UCommonActivatableWidgetStack.
 * The top screen is the one displayed and active. The host is as tall as the tallest screen it has displayed
 * (a ratchet), so a world panel drawn at desired size does not resize and re-centre when a shorter screen is
 * pushed; shorter screens stretch to that height (their panel fills it).
 *
 * Root screen:
 *  - If RootScreenClass is set, the host pushes it the first time it is constructed or receives a viewmodel.
 *  - The host's own viewmodel (the one the world panel gives it) is forwarded to the root screen whenever it is
 *    non-null and differs from the root's. A null host viewmodel is never forwarded, so a root screen that created its
 *    own from ViewModelClass keeps it.
 *  - PopScreen never removes the root; PopToRoot removes everything above it.
 *
 * Screens find their host with UMedXRScreenHost::FindHost(this) (the stack creates screens inside the host's widget
 * tree, so the host is their typed outer) or, for UMedXRHostedScreen subclasses, GetHost().
 *
 * Owns: the stack and, through it, the pushed screen instances (pooled by the stack).
 * Must not: hold training state; screens and viewmodels do.
 * Threading: game thread only.
 */
UCLASS(meta = (DisplayName = "MedXR Screen Host"))
class MEDXRUI_API UMedXRScreenHost : public UMedXRView
{
	GENERATED_BODY()

public:
	/**
	 * Pushes a screen of ScreenClass on top and makes it active. InViewModel, when non-null, is set on the screen
	 * before it activates; when null the screen keeps whatever it has (or creates one from its ViewModelClass).
	 * Returns the screen, or null if ScreenClass is null.
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|ScreenHost")
	UMedXRScreen* PushScreen(TSubclassOf<UMedXRScreen> ScreenClass, UMedXRViewModel* InViewModel = nullptr);

	template <typename T>
	T* PushScreen(UMedXRViewModel* InViewModel = nullptr)
	{
		return Cast<T>(PushScreen(T::StaticClass(), InViewModel));
	}

	/** Removes the top screen unless it is the only one. Returns true if a screen was removed. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|ScreenHost")
	bool PopScreen();

	/** Removes every screen above the bottom one. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|ScreenHost")
	void PopToRoot();

	/** Removes Screen wherever it is in the stack (it may be the root). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|ScreenHost")
	void RemoveScreen(UMedXRScreen* Screen);

	UFUNCTION(BlueprintPure, Category = "MedXR|ScreenHost")
	UMedXRScreen* GetActiveScreen() const;

	/** The bottom screen of the stack. */
	UFUNCTION(BlueprintPure, Category = "MedXR|ScreenHost")
	UMedXRScreen* GetRootScreen() const;

	UFUNCTION(BlueprintPure, Category = "MedXR|ScreenHost")
	int32 GetNumScreens() const;

	UCommonActivatableWidgetStack* GetStack() const { return Stack; }

	/** The height the host holds (the tallest screen displayed so far); 0 before any screen is measured. */
	float GetHeldHeight() const;

	/** The host a widget was pushed into (its typed outer), or null when it is not hosted. */
	UFUNCTION(BlueprintPure, Category = "MedXR|ScreenHost", meta = (DefaultToSelf = "Widget"))
	static UMedXRScreenHost* FindHost(const UObject* Widget);

	/** Fires when the displayed screen changes (push, pop). Null when the stack empties. */
	FOnMedXRActiveScreenChanged OnActiveScreenChanged;

protected:
	/** Screen pushed when the host is first constructed or given a viewmodel. Empty: the owner pushes screens itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|ScreenHost")
	TSubclassOf<UMedXRScreen> RootScreenClass;

	/** Cross-fade between screens. 0 swaps instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|ScreenHost", meta = (ClampMin = "0", Units = "s"))
	float TransitionDuration = 0.15f;

	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	/**
	 * True once the stack has its Slate widget. Screens added before that are listed by the stack but never
	 * activated or displayed by CommonUI (blank panel), so pushes wait for construction.
	 */
	bool IsStackLive() const;
	void EnsureRootScreen();
	void ForwardViewModelToRoot();
	void HandleDisplayedWidgetChanged(UCommonActivatableWidget* Widget);
	void RatchetHeightTo(const UWidget* Widget);

	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidgetStack> Stack;

	/** Wraps the stack; its min height is the tallest displayed screen so far. */
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> HeightBox;

	/** Pushes requested before construction, replayed in order by NativeConstruct. */
	UPROPERTY(Transient)
	TArray<TSubclassOf<UMedXRScreen>> PendingClasses;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMedXRViewModel>> PendingViewModels;

	FDelegateHandle DisplayedChangedHandle;

	/** The screen displayed before the current change; measured when it is replaced. */
	TWeakObjectPtr<UCommonActivatableWidget> LastDisplayed;
};

/** Host whose root is the hub (MainMenu). WidgetClass for the hub AMedXRWorldPanel, with ViewModelClass = UMedXRHubViewModel. */
UCLASS(meta = (DisplayName = "MedXR Hub Host"))
class MEDXRUI_API UMedXRHubHost : public UMedXRScreenHost
{
	GENERATED_BODY()

public:
	UMedXRHubHost(const FObjectInitializer& ObjectInitializer);
};

/** Host whose root is the pause screen. WidgetClass for the pause AMedXRWorldPanel, with ViewModelClass = UMedXRPauseViewModel. */
UCLASS(meta = (DisplayName = "MedXR Pause Host"))
class MEDXRUI_API UMedXRPauseHost : public UMedXRScreenHost
{
	GENERATED_BODY()

public:
	UMedXRPauseHost(const FObjectInitializer& ObjectInitializer);
};

/**
 * A screen that knows its host: pushes further screens onto it and pops itself.
 * Works unhosted too (GetHost() returns null; PopSelf then just deactivates).
 */
UCLASS(Abstract, ClassGroup = "MedXR")
class MEDXRUI_API UMedXRHostedScreen : public UMedXRScreen
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "MedXR|Screen")
	UMedXRScreenHost* GetHost() const;

	/** Pushes ScreenClass on this screen's host. Null if there is no host. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Screen")
	UMedXRScreen* PushOnHost(TSubclassOf<UMedXRScreen> ScreenClass, UMedXRViewModel* InViewModel = nullptr);

	/** Removes this screen from its host (or deactivates it when unhosted). */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Screen")
	void PopSelf();

private:
	friend class UMedXRScreenHost;

	TWeakObjectPtr<UMedXRScreenHost> Host;
};
