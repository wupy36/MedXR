#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "UObject/Interface.h"
#include "Widgets/MedXRView.h"
#include "MedXRWaveform.generated.h"

class SMedXRWaveGraph;
class UMedXRText;
class USizeBox;

UENUM(BlueprintType)
enum class EMedXRWaveChannel : uint8
{
	/** Airway pressure (Paw, cmH2O). Bone trace, baseline at PEEP. */
	Pressure,
	/** Flow (L/min). Cyan trace, bipolar around zero. */
	Flow,
	/** Volume (mL). Bone trace, baseline at zero. */
	Volume,
};

/** One channel's trace for the graph. */
struct MEDXRUI_API FMedXRWaveformData
{
	/** X = 0..1 across the graph (oldest to newest), Y = value in channel units. */
	TArray<FVector2f> Points;
	/** Vertical range of the graph in channel units. */
	float MinValue = 0.f;
	float MaxValue = 1.f;
	/** Dashed baseline (PEEP for pressure, 0 for flow). */
	float Baseline = 0.f;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UMedXRWaveformSource : public UInterface
{
	GENERATED_BODY()
};

/**
 * Supplies live waveform samples. Implemented by station viewmodels (e.g. the ventilator screen viewmodel), so the
 * UI does not depend on any station. Called every paint of a visible graph: keep it cheap, no allocation beyond Out.
 */
class MEDXRUI_API IMedXRWaveformSource
{
	GENERATED_BODY()

public:
	/** Fills Out for the channel. Returns false when there is no data (the graph then shows only its grid). */
	virtual bool GetWaveformData(EMedXRWaveChannel Channel, FMedXRWaveformData& Out) const = 0;
};

class UMedXRWaveform;

/** The graph area of a Waveform. Repaints every frame it is visible (volatile); reads data through its owner. */
UCLASS(NotBlueprintable, HideDropdown)
class MEDXRUI_API UMedXRWaveGraph : public UWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UMedXRWaveform> Owner;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TSharedPtr<SMedXRWaveGraph> MyGraph;
};

/**
 * Waveform (surface-000 well): head with channel name and unit, then a graph with three grid lines, a dashed
 * baseline and a 3 px trace. Default graph 480 x 120.
 *
 * Data: the viewmodel if it implements IMedXRWaveformSource, else SetSource(). Without any source it draws the
 * design system's demo breath (handy in the UMG designer and previews) unless bDemoWhenEmpty is false.
 */
UCLASS(meta = (DisplayName = "MedXR Waveform"))
class MEDXRUI_API UMedXRWaveform : public UMedXRView
{
	GENERATED_BODY()

public:
	/** Explicit data source; overrides the viewmodel. Null clears. Must implement IMedXRWaveformSource. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Waveform")
	void SetSource(UObject* InSource);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Waveform")
	void SetChannel(EMedXRWaveChannel InChannel);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Waveform")
	void SetGraphSize(FVector2D InSize);

	EMedXRWaveChannel GetChannel() const { return Channel; }
	bool ShowsDemoWhenEmpty() const { return bDemoWhenEmpty; }

	/** The source the graph reads (explicit source, else the viewmodel). May be null. */
	const IMedXRWaveformSource* ResolveSource() const;

	/** Demo trace from the design system (3 breaths), in normalised units. */
	static void MakeDemoData(EMedXRWaveChannel InChannel, FMedXRWaveformData& Out);

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;
	virtual void SynchronizeProperties() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Waveform")
	EMedXRWaveChannel Channel = EMedXRWaveChannel::Pressure;

	/** Empty uses "Paw" / "Flow". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Waveform")
	FText LabelOverride;

	/** Empty uses "cmH2O" / "L/min". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Waveform")
	FText UnitOverride;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Waveform")
	FVector2D GraphSize = FVector2D(480.0, 120.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Waveform")
	bool bDemoWhenEmpty = true;

private:
	void ApplyHead();

	UPROPERTY(Transient) TObjectPtr<UMedXRText> LabelText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> UnitText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> GraphBox;
	UPROPERTY(Transient) TObjectPtr<UMedXRWaveGraph> Graph;

	UPROPERTY(Transient)
	TObjectPtr<UObject> Source;
};
