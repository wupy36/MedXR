#include "Audio/MedXRAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
	const FName GainParam(TEXT("Gain"));
	const FName PitchParam(TEXT("Pitch Scale"));
}

TArray<FName> MedXRCue::All()
{
	return {
		UIHover, UIPress, UIBack, MenuOpen, MenuClose, ToggleOn, ToggleOff, Grab, Release, DialTick, FadeWhoosh,
		SnapSuccess, SnapMiss, Hint, SuccessFlourish,
		VentPowerOn, VentPowerOff, VentStart, VentStop, SettingConfirm, SettingPending, BreathInhale, BreathExhale,
		AlarmHigh, AlarmMedium, AlarmLow, AlarmSilence, AlarmCleared, CircuitConnect, CircuitDisconnect, ScenarioStart,
		RoomHub, RoomICU,
	};
}

UMedXRAudioSubsystem* UMedXRAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = (GEngine && WorldContext) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UMedXRAudioSubsystem>() : nullptr;
}

UAudioComponent* UMedXRAudioSubsystem::Play(const UObject* WorldContext, FName Cue, float Gain, float PitchScale)
{
	UMedXRAudioSubsystem* Audio = Get(WorldContext);
	return Audio ? Audio->PlayInternal(WorldContext, Cue, nullptr, Gain, PitchScale) : nullptr;
}

UAudioComponent* UMedXRAudioSubsystem::PlayAt(const UObject* WorldContext, FName Cue, const FVector& Location, float Gain, float PitchScale)
{
	UMedXRAudioSubsystem* Audio = Get(WorldContext);
	return Audio ? Audio->PlayInternal(WorldContext, Cue, &Location, Gain, PitchScale) : nullptr;
}

USoundBase* UMedXRAudioSubsystem::FindSound(FName Cue)
{
	if (const TObjectPtr<USoundBase>* Found = Loaded.Find(Cue))
	{
		return *Found;
	}
	const TSoftObjectPtr<USoundBase>* Soft = GetDefault<UMedXRSettings>()->SoundCues.Find(Cue);
	USoundBase* Sound = (Soft && !Soft->IsNull()) ? Soft->LoadSynchronous() : nullptr;
	if (!Sound)
	{
		UE_LOG(LogMedXRCore, Warning, TEXT("Audio: no sound for cue %s (Project Settings > MedXR Core > Audio)."), *Cue.ToString());
	}
	Loaded.Add(Cue, Sound); // remember misses too, so a missing cue warns once
	return Sound;
}

UAudioComponent* UMedXRAudioSubsystem::PlayInternal(const UObject* WorldContext, FName Cue, const FVector* Location, float Gain, float PitchScale)
{
	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	if (!Settings->bEnableSoundEffects)
	{
		return nullptr;
	}
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || !World->bAllowAudioPlayback || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	USoundBase* Sound = FindSound(Cue);
	if (!Sound)
	{
		return nullptr;
	}

	// Created stopped so the MetaSound inputs are set before the first audio block.
	UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, Sound, Settings->SoundEffectsVolume, 1.f, 0.f, nullptr, false, true);
	if (!Comp)
	{
		return nullptr;
	}
	if (Location)
	{
		Comp->bAllowSpatialization = true;
		Comp->SetWorldLocation(*Location);
	}
	else
	{
		Comp->bIsUISound = true; // menus play while the game is paused
	}
	Comp->SetFloatParameter(GainParam, Gain);
	Comp->SetFloatParameter(PitchParam, PitchScale);
	Comp->Play();

	if (Cue == MedXRCue::UIPress)
	{
		LastPress = Comp;
		LastPressFrame = GFrameCounter;
	}
	else if (Cue == MedXRCue::UIBack && LastPressFrame == GFrameCounter && LastPress.IsValid())
	{
		LastPress->Stop(); // the Back button's own press: let the Back cue speak for it
	}
	return Comp;
}

void UMedXRAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WorldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(this, &UMedXRAudioSubsystem::HandleWorldInitialized);
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		HandleWorldInitialized(World, UWorld::InitializationValues());
	}
}

void UMedXRAudioSubsystem::Deinitialize()
{
	FWorldDelegates::OnPostWorldInitialization.Remove(WorldInitHandle);
	if (UAudioComponent* Comp = Ambience.Get())
	{
		Comp->Stop();
	}
	Super::Deinitialize();
}

void UMedXRAudioSubsystem::HandleWorldInitialized(UWorld* World, const UWorld::InitializationValues IVS)
{
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	// Start on the next tick: the audio device and the level are fully up by then.
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			StartAmbience(W);
		}
	}));
}

void UMedXRAudioSubsystem::StartAmbience(UWorld* World)
{
	if (UAudioComponent* Old = Ambience.Get())
	{
		Old->Stop();
	}
	Ambience.Reset();

	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	if (!Settings->bEnableSoundEffects || !World->bAllowAudioPlayback)
	{
		return;
	}
	const FName Map(*UWorld::RemovePIEPrefix(World->GetMapName()));
	const FName* Cue = Settings->LevelAmbience.Find(Map);
	USoundBase* Sound = Cue ? FindSound(*Cue) : nullptr;
	if (!Sound)
	{
		return;
	}
	UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (Comp)
	{
		Comp->bIsUISound = true; // the room does not go silent when the menu pauses the game
		Comp->FadeIn(2.f, Settings->AmbienceVolume);
		Ambience = Comp;
		UE_LOG(LogMedXRCore, Log, TEXT("Audio: ambience %s for %s."), *Cue->ToString(), *Map.ToString());
	}
}
