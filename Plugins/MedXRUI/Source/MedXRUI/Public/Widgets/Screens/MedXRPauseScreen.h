#pragma once

#include "CoreMinimal.h"
#include "Widgets/Screens/MedXRScreenHost.h"
#include "MedXRPauseScreen.generated.h"

class UMedXRButton;
class UMedXRText;

/**
 * Pause panel (wrist Menu): 520 px, the StepCard panel look (surface-100, radius-lg, 2 px surface-200 ring).
 * "Ventilator · Learn" context line, "Paused" title, then full-width Resume, Restart, Settings, Show/Hide guides and
 * Return to hub. Settings pushes SettingsScreenClass (UMedXRPauseSettingsScreen) on the pause host; Done comes back.
 * Restart and Return to hub are hidden while bInHub is true.
 *
 * Viewmodel: UMedXRPauseViewModel (created from ViewModelClass if none is given). Buttons call its commands
 * (Resume, Restart, ToggleGuides, ReturnToHub); whoever owns the viewmodel (the game mode) binds their events.
 */
UCLASS(meta = (DisplayName = "MedXR Pause Screen"))
class MEDXRUI_API UMedXRPauseScreen : public UMedXRHostedScreen
{
	GENERATED_BODY()

public:
	UMedXRPauseScreen(const FObjectInitializer& ObjectInitializer);

	static constexpr float WidthPx = 520.f;

	/** Pushed on the host by the Settings button, with the viewmodel from UMedXRPauseViewModel::OpenSettings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Pause")
	TSubclassOf<UMedXRScreen> SettingsScreenClass;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	void HandleResume();
	void HandleRestart();
	void HandleSettings();
	void HandleToggleGuides();
	void HandleReturnToHub();

	UPROPERTY(Transient) TObjectPtr<UMedXRText> ContextText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> ResumeButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> RestartButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> SettingsButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> GuidesButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> HubButton;
};
