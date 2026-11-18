#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MedXRSessionLogger.generated.h"

USTRUCT(BlueprintType)
struct MEDXRCORE_API FMedXREvent
{
	GENERATED_BODY()

	/** Seconds since session start. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") double T = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FName Type;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString Detail;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FName Reason;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") float Value = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") float Value2 = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") bool bError = false;
};

USTRUCT(BlueprintType)
struct MEDXRCORE_API FMedXRSession
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString SessionId;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString Station;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString Build;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString Platform;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") FString StartUtc;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") double DurationSeconds = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") int32 ErrorCount = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MedXR") TArray<FMedXREvent> Events;
};

/**
 * Collects typed training events and writes one JSON (+ CSV) per session to Saved/Sessions/.
 * On Quest: adb pull /sdcard/Android/data/<package>/files/UnrealGame/MedXRSuite/MedXRSuite/Saved/Sessions
 * Owns: the in-memory session. Must not: interpret events (scoring belongs to stations/results panels).
 * Threading: game thread only.
 */
UCLASS()
class MEDXRCORE_API UMedXRSessionLogger : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Null-safe accessor; returns nullptr outside a game world (e.g. in automation tests). */
	static UMedXRSessionLogger* Get(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Telemetry")
	void BeginSession(const FString& Station);

	/** Writes the files and clears the session. Safe to call when no session is active. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Telemetry")
	void EndSession();

	UFUNCTION(BlueprintCallable, Category = "MedXR|Telemetry")
	void LogEvent(FName Type, const FString& Detail, FName Reason = NAME_None, float Value = 0.f, float Value2 = 0.f);

	UFUNCTION(BlueprintCallable, Category = "MedXR|Telemetry")
	void LogError(FName Type, const FString& Detail, FName Reason = NAME_None);

	UFUNCTION(BlueprintPure, Category = "MedXR|Telemetry")
	bool IsSessionActive() const { return bActive; }

	const FMedXRSession& GetSession() const { return Session; }

	/** Writes JSON + CSV for the current session; returns the JSON path, or empty on failure. */
	FString Flush() const;

	virtual void Deinitialize() override;

private:
	double Now() const;

	FMedXRSession Session;
	double StartSeconds = 0.0;
	bool bActive = false;
};
