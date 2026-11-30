#include "MedXRSettings.h"

#include "Audio/MedXRAudioSubsystem.h"
#include "Sound/SoundBase.h"

UMedXRSettings::UMedXRSettings()
{
	// Every cue defaults to the generated MetaSound of the same name; DefaultGame.ini can override any of them.
	for (const FName Cue : MedXRCue::All())
	{
		const FString Asset = FString::Printf(TEXT("MS_%s"), *Cue.ToString());
		SoundCues.Add(Cue, TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/MedXR/Audio/MetaSounds/%s.%s"), *Asset, *Asset))));
	}
	LevelAmbience.Add(TEXT("Hub"), MedXRCue::RoomHub);
	LevelAmbience.Add(TEXT("Anatomy"), MedXRCue::RoomHub);
	LevelAmbience.Add(TEXT("TrainingWard"), MedXRCue::RoomICU);
	LevelAmbience.Add(TEXT("Ventilator"), MedXRCue::RoomICU);
}
