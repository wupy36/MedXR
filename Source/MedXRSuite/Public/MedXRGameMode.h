#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MedXRGameMode.generated.h"

/**
 * Game mode shared by the hub and both stations.
 * Owns: default pawn selection and the session lifecycle per level.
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

private:
	UFUNCTION()
	void HandleReturnToHub();
};
