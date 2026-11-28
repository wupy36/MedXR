#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MedXRGameMode.generated.h"

class AMedXRPawn;
class AMedXRWorldPanel;
class UInputComponent;
class UWidgetInteractionComponent;

/**
 * Game mode shared by the hub and both stations.
 * Owns: default pawn selection, the session lifecycle per level, the level fade-in, desktop input mode and the pause menu.
 * Pause menu: the wrist Menu button (and Escape or M on desktop) toggles it. Opening spawns, or shows again, a world panel
 * hosting UMedXRPauseHost in front of the player with a fresh UMedXRPauseViewModel, then pauses; closing unpauses and hides it.
 * Desktop (no HMD): a mouse-driven widget pointer on the pawn, so the cursor can click world panels, and
 * right-mouse-drag look (AMedXRPawn::AddDesktopLook).
 * Must not: contain station logic (that lives in the station plugins).
 * Threading: game thread only.
 */
UCLASS()
class AMedXRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMedXRGameMode();

protected:
	/** Station name for the session file: the map name, or empty in the hub (no session is recorded there). */
	FString GetStationName() const;

	virtual void StartPlay() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Wrist Menu button / Escape: opens the pause menu, or closes it if open. */
	UFUNCTION()
	void TogglePause();

	void OpenPauseMenu();
	void ClosePauseMenu();
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }

private:
	/** Pawn's OnReturnToHubRequested and the pause menu: the training subsystem's fade-out travel to the hub. */
	UFUNCTION()
	void HandleReturnToHub();

	/** Desktop pointer: left mouse button presses and releases on whatever world widget is under the cursor. */
	void HandleDesktopClickPressed();
	void HandleDesktopClickReleased();

	/** Desktop look: mouse deltas turn the pawn's camera while the right mouse button is held. */
	void HandleDesktopLookX(float Value);
	void HandleDesktopLookY(float Value);

	// Pause viewmodel commands.
	void HandlePauseResume();
	void HandlePauseRestart();
	void HandlePauseReturnToHub();
	void HandlePauseGuidesChanged();

	AMedXRPawn* GetMedXRPawn() const;

	/**
	 * Puts the pause panel between the player and every station panel: PauseMenuDistanceCm along the level view
	 * direction, pulled in front of anything the view trace hits first (never closer than PauseMenuMinDistanceCm),
	 * PauseMenuDropCm below the eyes, facing the player. Station panels sit 85 cm or more away, so 60 cm clears them.
	 */
	void PlacePauseMenu();

	/** No HMD (desktop testing): visible mouse cursor and GameAndUI input; Escape and M toggle the pause menu. */
	void ConfigureDesktopInput(APlayerController& PC);

	/** Binds the pawn delegates and picks VR or desktop input. Runs one tick after BeginPlay, once PIE has set up the player and the XR state. */
	void SetUpLocalPlayer();

	/** Desktop only: CommonUI input config for the open (UI only, free cursor) or closed (game and UI) pause menu. */
	void ApplyDesktopInputConfig(bool bMenuOpen) const;

	UPROPERTY(Transient)
	TObjectPtr<AMedXRWorldPanel> PausePanel;

	UPROPERTY(Transient)
	TObjectPtr<UInputComponent> DesktopInput;

	/** Desktop only: traces from the mouse cursor (InteractionSource Mouse), ticks while paused. */
	UPROPERTY(Transient)
	TObjectPtr<UWidgetInteractionComponent> DesktopPointer;

	bool bDesktopPointerPressed = false;

	bool bPauseMenuOpen = false;
	bool bDesktop = false;
};
