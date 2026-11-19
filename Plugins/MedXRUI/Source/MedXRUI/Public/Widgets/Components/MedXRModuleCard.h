#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Widgets/MedXRView.h"
#include "MedXRModuleCard.generated.h"

class UBorder;
class UMedXRButton;
class UMedXRIcon;
class UMedXRModuleCardViewModel;
class UMedXRProgressBars;
class UMedXRText;
class UHorizontalBox;
class USizeBox;
class UWidget;
class UOverlaySlot;

/** Invisible hit area covering a ModuleCard. The card draws hover/selected itself. */
UCLASS(NotBlueprintable, HideDropdown)
class MEDXRUI_API UMedXRCardFaceButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMedXRCardFaceButton(const FObjectInitializer& ObjectInitializer);
	virtual bool Initialize() override;
};

/**
 * ModuleCard (320 px): art well, title, description, meta ("15 min · 2 of 5 steps"), step progress and, when
 * selected, Restart (if there is progress) + Start/Resume. Hover and selected lift the card 8 px; hover adds a
 * 3 px ink outline, selected a 3 px teal ring. Locked cards show "Coming soon" and cannot be selected.
 *
 * Viewmodel: UMedXRModuleCardViewModel (SetViewModel). Pointing at the card and pulling the trigger calls
 * RequestSelect(); the action buttons call RequestRestart()/RequestStart().
 */
UCLASS(meta = (DisplayName = "MedXR Module Card"))
class MEDXRUI_API UMedXRModuleCard : public UMedXRView
{
	GENERATED_BODY()

public:
	UMedXRModuleCardViewModel* GetCardViewModel() const;

	bool IsHovered() const { return bHovered; }

	/**
	 * Keeps the card's height constant: the actions row's space is reserved while unselected and the visible card
	 * ends above it. Use on world-space panels drawn at desired size, where a growing card would resize (and
	 * re-centre) the whole panel under the pointer. The hub turns this on.
	 */
	UFUNCTION(BlueprintCallable, Category = "MedXR|ModuleCard")
	void SetReserveActionSpace(bool bReserve);

protected:
	virtual void BuildDefaultTree(UWidgetTree& Tree) override;
	virtual void NativeRefresh() override;

private:
	void UpdateFrame();
	void HandleFaceClicked();
	void HandleFaceHovered();
	void HandleFaceUnhovered();
	void HandleStart();
	void HandleRestart();

	UPROPERTY(Transient) TObjectPtr<USizeBox> Root;
	UPROPERTY(Transient) TObjectPtr<UBorder> OuterRing;
	UPROPERTY(Transient) TObjectPtr<UBorder> Background;
	UPROPERTY(Transient) TObjectPtr<UMedXRCardFaceButton> Face;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> Art;
	UPROPERTY(Transient) TObjectPtr<UWidget> SoonBox;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> TitleText;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> DescriptionText;
	UPROPERTY(Transient) TObjectPtr<UMedXRIcon> MetaIcon;
	UPROPERTY(Transient) TObjectPtr<UMedXRText> MetaText;
	UPROPERTY(Transient) TObjectPtr<UMedXRProgressBars> Progress;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Actions;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> RestartButton;
	UPROPERTY(Transient) TObjectPtr<UMedXRButton> StartButton;

	UPROPERTY(Transient) TObjectPtr<UOverlaySlot> OuterRingSlot;
	UPROPERTY(Transient) TObjectPtr<UOverlaySlot> BackgroundSlot;
	UPROPERTY(Transient) TObjectPtr<UOverlaySlot> FaceSlot;

	bool bHovered = false;
	bool bReserveActionSpace = false;
};
