#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Style/MedXRStyle.h"
#include "Style/MedXRVectorArt.h"
#include "MedXRIcon.generated.h"

class SMedXRVectorArt;

/**
 * A design-system icon or module art, drawn as vectors so it stays sharp at any panel distance.
 * Icons default to 24 px; the art keeps its aspect ratio inside Size.
 */
UCLASS(meta = (DisplayName = "MedXR Icon"))
class MEDXRUI_API UMedXRIcon : public UWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetIcon(EMedXRIcon InIcon);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetModuleArt(EMedXRModuleArt InArt);

	/** Arbitrary art (e.g. the SnapTarget bone). Cleared by SetIcon/SetModuleArt. */
	void SetCustomArt(const FMedXRVectorArt& InArt);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetColorToken(EMedXRColor InToken);

	/** Explicit colour; overrides the token until SetColorToken is called again. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetColor(FLinearColor InColor);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetAccentToken(EMedXRColor InToken);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Icon")
	void SetSize(FVector2D InSize);

	EMedXRIcon GetIcon() const { return Icon; }
	FLinearColor GetResolvedColor() const;

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon")
	EMedXRIcon Icon = EMedXRIcon::Check;

	/** When set, draws module art instead of the icon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon")
	EMedXRModuleArt ModuleArt = EMedXRModuleArt::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon")
	EMedXRColor ColorToken = EMedXRColor::Ink;

	/** Colour of accent marks (the "!" inside AlertFilled). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon")
	EMedXRColor AccentToken = EMedXRColor::SignalRed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon")
	FVector2D Size = FVector2D(24.0, 24.0);

	/** Stroke width multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MedXR|Icon", meta = (ClampMin = "0.1"))
	float StrokeScale = 1.f;

private:
	FMedXRVectorArt ResolveArt() const;

	TSharedPtr<SMedXRVectorArt> MyArt;
	TOptional<FLinearColor> ColorOverride;
	TOptional<FMedXRVectorArt> CustomArt;
};
