#include "MedXRGameMode.h"

#include "Interaction/MedXRPawn.h"
#include "Kismet/GameplayStatics.h"
#include "Telemetry/MedXRSessionLogger.h"

AMedXRGameMode::AMedXRGameMode()
{
	DefaultPawnClass = AMedXRPawn::StaticClass();
}

void AMedXRGameMode::StartPlay()
{
	// Before Super::StartPlay dispatches BeginPlay, so station actors can log from their own BeginPlay.
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		const FString StationName = GetStationName();
		if (!StationName.IsEmpty())
		{
			Logger->BeginSession(StationName);
		}
	}
	Super::StartPlay();
}

void AMedXRGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AMedXRPawn* Pawn = Cast<AMedXRPawn>(PC->GetPawn()))
		{
			Pawn->OnReturnToHubRequested.AddDynamic(this, &AMedXRGameMode::HandleReturnToHub);
		}
	}
}

FString AMedXRGameMode::GetStationName() const
{
	FString Map = UGameplayStatics::GetCurrentLevelName(this, true);
	return Map.Equals(TEXT("Hub"), ESearchCase::IgnoreCase) ? FString() : Map;
}

void AMedXRGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->EndSession();
	}
	Super::EndPlay(Reason);
}

void AMedXRGameMode::HandleReturnToHub()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/MedXR/Maps/Hub")));
}
