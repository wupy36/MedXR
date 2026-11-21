#pragma once

#include "CoreMinimal.h"
#include "Training/MedXRTrainingTypes.h"
#include "Widgets/MedXRView.h"
#include "MedXRSegmentedControl.generated.h"

class UCommonBorder;
class UHorizontalBox;
class UMedXRButton;

/** One option of a SegmentedControl. */
USTRUCT(BlueprintType)
struct MEDXRUI_API FMedXRSegmentOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Segment")
	FText Label;

	/** Caption under the label; empty hides it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Segment")
	FText Hint;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMedXRSegmentChanged, int32, SelectedIndex);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMedXRSegmentChangedNative, int32 /*SelectedIndex*/);

/**
 * SegmentedControl: a surface-200 track (radius-md, 4 px padding and gap) of 64 x 168 px minimum options.
 * Exactly one option is selected (brand-teal, surface-000 text). Used for Learn/Practice/Assess and settings.
 *
 * Needs no viewmodel: the owner sets options and the selection, and listens to OnSelectionChanged
 * (only user clicks broadcast unless SetSelectedIndex is asked to).
 */
UCLASS(meta = (DisplayName = "MedXR Segmented Control"))
class MEDXRUI_API UMedXRSegmentedControl : public UMedXRView
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "MedXR|Segment")
	void SetOptions(const TArray<FMedXRSegmentOption>& InOptions);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Segment")
	void SetSelectedIndex(int32 InIndex, bool bBroadcast = false);

	UFUNCTION(BlueprintPure, Category = "MedXR|Segment")
	int32 GetSelectedIndex() const { return SelectedIndex; }

	/** What a click on option Index does: selects it and broadcasts if it changed. Also for gamepad/keyboard input. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Segment")
	void SelectOptionFromUser(int32 Index) { SetSelectedIndex(Index, true); }

	const TArray<FMedXRSegmentOption>& GetOptions() const { return Options; }

	/**
	 * Fill: the track spans the width it is given and the options share it equally (settings rows). Off (default):
	 * the track hugs its options, each at least 168 px (the hub's mode switch).
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Segment")
	void SetFillWidth(bool bFill);

	/** Learn / Practice / Assess with the design system's hints, in EMedXRTrainingMode order. */
	static TArray<FMedXRSegmentOption> TrainingModeOptions();

	/** Fired when the user picks a different option. */
	UPROPERTY(BlueprintAssignable, Category = "MedXR|Segment")
	FOnMedXRSegmentChanged OnSelectionChanged;

	/** Native twin of OnSelectionChanged (AddUObject/AddLambda), broadcast at the same time. */
	FOnMedXRSegmentChangedNative OnSelectionChangedNative;

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Segment")
	TArray<FMedXRSegmentOption> Options;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Segment")
	int32 SelectedIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Segment")
	bool bFillWidth = false;

private:
	void RebuildOptions();
	void ApplySelection();

	void ApplyTrackAlignment();

	UPROPERTY(Transient) TObjectPtr<UCommonBorder> TrackBorder;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Track;
	UPROPERTY(Transient) TArray<TObjectPtr<UMedXRButton>> Buttons;
};
