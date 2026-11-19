#pragma once

#include "CoreMinimal.h"
#include "Widgets/Screens/MedXRScreenHost.h"
#include "MedXRHubScreen.generated.h"

class UHorizontalBox;
class UMedXRButton;
class UMedXRModuleCardViewModel;
class UMedXRSegmentedControl;
class UMedXRSettingsViewModel;
class UMedXRText;

/**
 * The hub (MainMenu), 1104 px, surface-100, radius-lg, 32 px padding, 24 px between sections:
 *  - header: Display title and muted subtitle; on the right the user (icon + name) and the Settings gear,
 *  - mode switch: SegmentedControl Learn / Practice / Assess,
 *  - cards row: one UMedXRModuleCard per hub card, 24 px apart, 8 px headroom for the hover/selected lift,
 *  - footer: hand icon and the input hint.
 *
 * Viewmodel: UMedXRHubViewModel (created from ViewModelClass if none is given). The gear pushes SettingsScreenClass
 * onto this screen's host with a new UMedXRSettingsViewModel whose context is the host; without a host the gear is hidden.
 */
UCLASS(meta = (DisplayName = "MedXR Hub Screen"))
class MEDXRUI_API UMedXRHubScreen : public UMedXRHostedScreen
{
	GENERATED_BODY()

public:
	UMedXRHubScreen(const FObjectInitializer& ObjectInitializer);

	static constexpr float WidthPx = 1104.f;

	/** Pushes the settings screen on the host. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Hub")
	void OpenSettings();

protected:
	/**
	 * Pushed by the gear. Each time, the hub creates a fresh UMedXRSettingsViewModel (outer and context: the host),
	 * so the screen shows the current comfort settings; the previous one is deinitialised.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Hub")
	TSubclassOf<UMedXRScreen> SettingsScreenClass;

	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual void NativeOnActivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual void NativeDestruct() override;

private:
	void RebuildCards(const TArray<TObjectPtr<UMedXRModuleCardViewModel>>& Cards);

	UFUNCTION() void HandleModeChanged(int32 Index);
	void HandleSettingsClicked();

	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> SubtitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> UserText;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> SettingsButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRSegmentedControl> ModeControl;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> CardRow;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> LoadingText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> FooterText;

	/** The card viewmodels the row was built from, to rebuild only when the list changes. */
	UPROPERTY(Transient) TArray<TObjectPtr<UMedXRModuleCardViewModel>> BuiltCards;

	/** The viewmodel handed to the last Settings screen pushed. */
	UPROPERTY(Transient) TObjectPtr<UMedXRSettingsViewModel> SettingsViewModel;
};
