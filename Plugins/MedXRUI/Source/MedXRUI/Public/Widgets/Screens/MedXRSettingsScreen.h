#pragma once

#include "CoreMinimal.h"
#include "Widgets/Screens/MedXRScreenHost.h"
#include "MedXRSettingsScreen.generated.h"

class UMedXRButton;
class UMedXRSegmentedControl;
class UMedXRText;
class UVerticalBox;

/**
 * Comfort settings (hub > gear): 1104 px like the hub, so the hub panel keeps its size when this is pushed over it.
 * Rows: Play position Standing/Seated, Turning Snap/Smooth, Main hand Right/Left, Haptics Off/Low/Medium/High,
 * each a label on the left and a SegmentedControl on the right. Done pops the screen.
 *
 * Viewmodel: UMedXRSettingsViewModel (created from ViewModelClass when pushed without one). Each pick calls
 * its Choose* command, which writes through to the training subsystem.
 */
UCLASS(meta = (DisplayName = "MedXR Settings Screen"))
class MEDXRUI_API UMedXRSettingsScreen : public UMedXRHostedScreen
{
	GENERATED_BODY()

public:
	UMedXRSettingsScreen(const FObjectInitializer& ObjectInitializer);

	static constexpr float WidthPx = 1104.f;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	/** Builds one "label + control" row and returns the control. */
	UMedXRSegmentedControl* AddSettingRow(UWidgetTree& Tree, UVerticalBox& Column, FName Name, const FText& Label,
		const FText& Hint, TArray<FText> OptionLabels, bool bFirst);

	UFUNCTION() void HandleSeatedChanged(int32 Index);
	UFUNCTION() void HandleTurnChanged(int32 Index);
	UFUNCTION() void HandleHandChanged(int32 Index);
	UFUNCTION() void HandleHapticsChanged(int32 Index);
	void HandleDone();

	UPROPERTY(Transient) TObjectPtr<UMedXRSegmentedControl> SeatedControl;
	UPROPERTY(Transient) TObjectPtr<UMedXRSegmentedControl> TurnControl;
	UPROPERTY(Transient) TObjectPtr<UMedXRSegmentedControl> HandControl;
	UPROPERTY(Transient) TObjectPtr<UMedXRSegmentedControl> HapticsControl;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> DoneButton;
};
