#pragma once

#include "CoreMinimal.h"
#include "Widgets/MedXRView.h"
#include "MedXRSnapStatus.generated.h"

class UMedXRIcon;
class UMedXRText;

/**
 * SnapTarget status (176 px): the bone silhouette in the piece's state, then an icon + status word and a hint.
 *  - Ghost "Target": ink-muted at 30 %.
 *  - Held "Holding": bone piece.
 *  - Near "Almost there": amber ring around the piece.
 *  - Placed "Placed": teal piece with a check badge.
 *  - Wrong "Wrong spot": red ring with a cross badge.
 * Shape and icon change with every state as well as colour (never colour alone).
 *
 * Viewmodel: UMedXRSnapViewModel. bVisible false collapses it.
 */
UCLASS(meta = (DisplayName = "MedXR Snap Status"))
class MEDXRUI_API UMedXRSnapStatus : public UMedXRView
{
	GENERATED_BODY()

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> GhostLayer;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> RingLayer;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> PieceLayer;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> BadgeLayer;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> StatusIcon;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> StatusText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> HintText;
};
