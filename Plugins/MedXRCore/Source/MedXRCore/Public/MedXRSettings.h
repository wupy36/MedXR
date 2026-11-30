#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MedXRSettings.generated.h"

class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
class USoundBase;

/**
 * Global interaction tunables (Project Settings > Plugins > MedXR Core).
 * Owns: every number the interaction layer would otherwise hard-code.
 * Must not: hold per-station data (that lives in station DataAssets).
 * Threading: read on the game thread via GetDefault<UMedXRSettings>().
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MedXR Core"))
class MEDXRCORE_API UMedXRSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UMedXRSettings();

	// ---- Audio ----
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	bool bEnableSoundEffects = true;

	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float SoundEffectsVolume = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float AmbienceVolume = 1.f;

	/** Cue name -> sound. Defaults: /Game/MedXR/Audio/MetaSounds/MS_<Cue> (built by Content/Python/medxr_audio_build.py). */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TMap<FName, TSoftObjectPtr<USoundBase>> SoundCues;

	/** Map asset name (e.g. Hub) -> looping ambience cue played while that level is loaded. */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TMap<FName, FName> LevelAmbience;

	// ---- Hover / select ----
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0.5", Units = "cm"))
	float HoverRadiusCm = 6.f;

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0.1", Units = "cm"))
	float PokeRadiusCm = 2.f;

	/** Grab engages above this value (0..1) and releases below SelectReleaseThreshold (hysteresis). */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", ClampMax = "1"))
	float SelectPressThreshold = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", ClampMax = "1"))
	float SelectReleaseThreshold = 0.4f;

	/**
	 * Controllers: the trigger alone grabs objects and presses UI; the grip (side) button does nothing on its own.
	 * Holding grip as well while grabbing still enters precision mode. Hand tracking is unaffected (pinch or fist).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bTriggerOnlyGrab = true;

	/** Live input readout (source, trigger, grip, what the ray is on) above each hand, for on-device debugging. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bShowInputDebug = false;

	/** Show a short "Trigger" hint on each controller until that hand first uses the trigger. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bShowControllerHints = true;

	/**
	 * Controllers: when nothing is within reach, the trigger grabs the interactable the aim ray points at.
	 * Grabbables are pulled to the hand; dials and other fixed interactables are worked from a distance.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bRayGrab = true;

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "10", Units = "cm"))
	float RayGrabMaxDistanceCm = 300.f;

	/** Hand tracking: a ray from the shoulder through the index knuckle; pinch presses the push button or UI panel it is on. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bHandRayButtons = true;

	/** While holding with a controller, thumbstick forward/back pushes the object out along the ray or pulls it in. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float HoldPushSpeedCmPerSec = 80.f;

	/** While holding with a controller, thumbstick left/right turns the object about the vertical axis through its centre. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", Units = "DegreesPerSecond"))
	float HoldRotateSpeedDegPerSec = 120.f;

	/** Length of the controller ray when it points at nothing (0 hides it until it hits a panel or object). */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float PointerIdleLengthCm = 50.f;

	/** The wrist Menu/Guides buttons. Off: the X or Y controller button opens the menu (Guides lives there too). */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bShowWristMenu = false;

	/**
	 * Controller model offset from the OpenXR grip pose. Meta's meshes are authored for its legacy OVR pose,
	 * which is pitched relative to the OpenXR grip.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	FRotator ControllerModelRotation = FRotator(-90.f, 0.f, 0.f);

	UPROPERTY(Config, EditAnywhere, Category = "Interaction", meta = (Units = "cm"))
	FVector ControllerModelOffset = FVector::ZeroVector;

	/**
	 * When true, a tracked hand wins over a controller for that side each frame. Keep false on Quest: the runtime
	 * also reports hand joints generated from a held controller, which would hide the trigger.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bPreferHandTracking = false;

	/** Hand tracking: show Meta's tracked hand mesh (when the Meta XR plugin is present) instead of the placeholder sphere. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	bool bShowTrackedHandMesh = true;

	/** Material for the tracked hand mesh. Must be flagged "Used with Skeletal Mesh". Empty: the runtime's default material. */
	UPROPERTY(Config, EditAnywhere, Category = "Interaction")
	TSoftObjectPtr<UMaterialInterface> TrackedHandMaterial;

	// ---- Precision mode ----
	UPROPERTY(Config, EditAnywhere, Category = "Precision", meta = (ClampMin = "0.05", ClampMax = "1"))
	float PrecisionMotionScale = 0.25f;

	/** One Euro filter, position channel. Units: cm and cm/s. Tune on device. */
	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroMinCutoff = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroBeta = 0.02f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroDCutoff = 1.0f;

	/** One Euro filter, rotation channel. Speed is measured in deg/s. */
	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroRotMinCutoff = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Precision")
	float OneEuroRotBeta = 0.004f;

	// ---- Haptics ----
	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticGrabAmplitude = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (Units = "s"))
	float HapticGrabDuration = 0.06f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticTickAmplitude = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (Units = "s"))
	float HapticTickDuration = 0.015f;

	/** Light pulse when a ray first lands on a button (design system: Button hover). */
	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticUIHoverAmplitude = 0.3f;

	/** Firm pulse when a UI button is pressed (design system: Button press). */
	UPROPERTY(Config, EditAnywhere, Category = "Haptics", meta = (ClampMin = "0", ClampMax = "1"))
	float HapticUIPressAmplitude = 1.0f;

	// ---- World-space UI pointer ----
	/** Ray length for pointing at world-space panels. */
	UPROPERTY(Config, EditAnywhere, Category = "UI Pointer", meta = (ClampMin = "10", Units = "cm"))
	float PointerMaxDistanceCm = 400.f;

	/** Pitch of the ray relative to the grip pose. OpenXR grip X runs along the handle, so the ray is tilted down to point where the hand aims. */
	UPROPERTY(Config, EditAnywhere, Category = "UI Pointer", meta = (Units = "deg"))
	float PointerPitchOffsetDeg = -35.f;

	UPROPERTY(Config, EditAnywhere, Category = "UI Pointer", meta = (ClampMin = "0.05", Units = "cm"))
	float PointerRayThicknessCm = 0.3f;

	// ---- Comfort and travel ----
	/** View raise for seated play (comfort setting). */
	UPROPERTY(Config, EditAnywhere, Category = "Comfort", meta = (Units = "cm"))
	float SeatedHeightOffsetCm = 45.f;

	UPROPERTY(Config, EditAnywhere, Category = "Comfort", meta = (ClampMin = "0", Units = "s"))
	float FadeSeconds = 0.4f;

	/** Fade colour: the design system's surface-000 (never pure black on OLED). */
	UPROPERTY(Config, EditAnywhere, Category = "Comfort")
	FLinearColor FadeColor = FLinearColor::FromSRGBColor(FColor(0x0e, 0x14, 0x18));

	UPROPERTY(Config, EditAnywhere, Category = "Comfort", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> HubLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/MedXR/Maps/Hub.Hub")));

	// ---- Enhanced Input assets (created by Content/Python/medxr_bootstrap.py) ----
	// OpenXR builds its action sets from mapping contexts listed in Enhanced Input's Default Mapping Contexts
	// at session start, so these must be assets. If they are missing, the controller source falls back to raw keys.
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputMappingContext> HandsMappingContext;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> SelectLeftAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> SelectRightAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> GripLeftAction;

	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> GripRightAction;

	/** X/Y menu button. OpenXR delivers engine-bound buttons only as action values, never as key events. */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UInputAction> MenuAction;
};
