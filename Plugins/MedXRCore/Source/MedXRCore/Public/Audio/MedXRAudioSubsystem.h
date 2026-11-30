#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MedXRAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;
class UWorld;

/**
 * Sound cue names shared by every module. Project Settings > MedXR Core > Audio maps each name to a sound; the
 * defaults point at the MetaSounds built by Content/Python/medxr_audio_build.py (/Game/MedXR/Audio/MetaSounds/MS_<Cue>).
 */
namespace MedXRCue
{
	// Shared interaction
	inline const FLazyName UIHover(TEXT("UI_Hover"));
	inline const FLazyName UIPress(TEXT("UI_Press"));
	inline const FLazyName UIBack(TEXT("UI_Back"));
	inline const FLazyName MenuOpen(TEXT("Menu_Open"));
	inline const FLazyName MenuClose(TEXT("Menu_Close"));
	inline const FLazyName ToggleOn(TEXT("Toggle_On"));
	inline const FLazyName ToggleOff(TEXT("Toggle_Off"));
	inline const FLazyName Grab(TEXT("Grab"));
	inline const FLazyName Release(TEXT("Release"));
	inline const FLazyName DialTick(TEXT("Dial_Tick"));
	inline const FLazyName FadeWhoosh(TEXT("Fade_Whoosh"));
	inline const FLazyName SnapSuccess(TEXT("Snap_Success"));
	inline const FLazyName SnapMiss(TEXT("Snap_Miss"));
	inline const FLazyName Hint(TEXT("Hint"));
	inline const FLazyName SuccessFlourish(TEXT("Success_Flourish"));
	// Ventilator
	inline const FLazyName VentPowerOn(TEXT("Vent_PowerOn"));
	inline const FLazyName VentPowerOff(TEXT("Vent_PowerOff"));
	inline const FLazyName VentStart(TEXT("Vent_Start"));
	inline const FLazyName VentStop(TEXT("Vent_Stop"));
	inline const FLazyName SettingConfirm(TEXT("Setting_Confirm"));
	inline const FLazyName SettingPending(TEXT("Setting_Pending"));
	inline const FLazyName BreathInhale(TEXT("Breath_Inhale"));
	inline const FLazyName BreathExhale(TEXT("Breath_Exhale"));
	inline const FLazyName AlarmHigh(TEXT("Alarm_High"));
	inline const FLazyName AlarmMedium(TEXT("Alarm_Medium"));
	inline const FLazyName AlarmLow(TEXT("Alarm_Low"));
	inline const FLazyName AlarmSilence(TEXT("Alarm_Silence"));
	inline const FLazyName AlarmCleared(TEXT("Alarm_Cleared"));
	inline const FLazyName CircuitConnect(TEXT("Circuit_Connect"));
	inline const FLazyName CircuitDisconnect(TEXT("Circuit_Disconnect"));
	inline const FLazyName ScenarioStart(TEXT("Scenario_Start"));
	// Ambience
	inline const FLazyName RoomHub(TEXT("Room_Hub"));
	inline const FLazyName RoomICU(TEXT("Room_ICU"));

	/** Every cue above, for the default settings map. */
	MEDXRCORE_API TArray<FName> All();
}

/**
 * Plays the named sound cues and the per-level ambience.
 * Owns: loading and keeping the cue sounds alive, the ambience loop for the current level.
 * Must not: know what triggers a cue. Stations and interaction code call Play / PlayAt.
 * Threading: game thread.
 */
UCLASS()
class MEDXRCORE_API UMedXRAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UMedXRAudioSubsystem* Get(const UObject* WorldContext);

	/** 2D cue (UI); still audible while the game is paused. Null when audio is off, the cue is unmapped, or there is no audio device. */
	static UAudioComponent* Play(const UObject* WorldContext, FName Cue, float Gain = 1.f, float PitchScale = 1.f);

	/** Cue at a world position, attenuated by the sound's own attenuation settings. */
	static UAudioComponent* PlayAt(const UObject* WorldContext, FName Cue, const FVector& Location, float Gain = 1.f, float PitchScale = 1.f);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Audio", meta = (WorldContext = "WorldContext", DisplayName = "Play MedXR Cue"))
	static void PlayCue2D(const UObject* WorldContext, FName Cue) { Play(WorldContext, Cue); }

	UFUNCTION(BlueprintCallable, Category = "MedXR|Audio", meta = (WorldContext = "WorldContext", DisplayName = "Play MedXR Cue At Location"))
	static void PlayCueAtLocation(const UObject* WorldContext, FName Cue, FVector Location) { PlayAt(WorldContext, Cue, Location); }

	/** The sound mapped to a cue (loaded on first use and kept alive), or null. */
	USoundBase* FindSound(FName Cue);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	UAudioComponent* PlayInternal(const UObject* WorldContext, FName Cue, const FVector* Location, float Gain, float PitchScale);
	void HandleWorldInitialized(UWorld* World, const UWorld::InitializationValues IVS);
	void StartAmbience(UWorld* World);

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<USoundBase>> Loaded;

	TWeakObjectPtr<UAudioComponent> Ambience;
	/** The last UI press, so a Back cue in the same frame replaces it instead of layering on top. */
	TWeakObjectPtr<UAudioComponent> LastPress;
	uint64 LastPressFrame = 0;
	FDelegateHandle WorldInitHandle;
};
