#include "Telemetry/MedXRSessionLogger.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "JsonObjectConverter.h"
#include "MedXRCore.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

UMedXRSessionLogger* UMedXRSessionLogger::Get(const UObject* WorldContext)
{
	if (!WorldContext || !GEngine)
	{
		return nullptr;
	}
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UMedXRSessionLogger>() : nullptr;
}

double UMedXRSessionLogger::Now() const
{
	return FPlatformTime::Seconds() - StartSeconds;
}

void UMedXRSessionLogger::BeginSession(const FString& Station)
{
	if (bActive)
	{
		EndSession();
	}

	Session = FMedXRSession();
	Session.SessionId = FString::Printf(TEXT("%s_%s_%s"), *FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")), *Station,
		*FGuid::NewGuid().ToString(EGuidFormats::Short));
	Session.Station = Station;
	Session.Build = FApp::GetBuildVersion();
	Session.Platform = FString(FPlatformProperties::IniPlatformName());
	Session.StartUtc = FDateTime::UtcNow().ToIso8601();

	StartSeconds = FPlatformTime::Seconds();
	bActive = true;
	LogEvent(TEXT("SessionStart"), Station);
	UE_LOG(LogMedXRCore, Log, TEXT("Session %s started"), *Session.SessionId);
}

void UMedXRSessionLogger::EndSession()
{
	if (!bActive)
	{
		return;
	}
	LogEvent(TEXT("SessionEnd"), Session.Station);
	Session.DurationSeconds = Now();
	const FString Path = Flush();
	UE_LOG(LogMedXRCore, Log, TEXT("Session %s written to %s"), *Session.SessionId, *Path);
	bActive = false;
}

void UMedXRSessionLogger::LogEvent(FName Type, const FString& Detail, FName Reason, float Value, float Value2)
{
	if (!bActive)
	{
		return;
	}
	FMedXREvent& E = Session.Events.AddDefaulted_GetRef();
	E.T = Now();
	E.Type = Type;
	E.Detail = Detail;
	E.Reason = Reason;
	E.Value = Value;
	E.Value2 = Value2;
}

void UMedXRSessionLogger::LogError(FName Type, const FString& Detail, FName Reason)
{
	UE_LOG(LogMedXRCore, Warning, TEXT("MedXR error %s: %s (%s)"), *Type.ToString(), *Detail, *Reason.ToString());
	if (!bActive)
	{
		return;
	}
	LogEvent(Type, Detail, Reason);
	Session.Events.Last().bError = true;
	++Session.ErrorCount;
}

FString UMedXRSessionLogger::Flush() const
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Sessions");

	FString Json;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Session, Json))
	{
		UE_LOG(LogMedXRCore, Error, TEXT("Failed to serialise session %s"), *Session.SessionId);
		return FString();
	}

	const FString JsonPath = Dir / (Session.SessionId + TEXT(".json"));
	if (!FFileHelper::SaveStringToFile(Json, *JsonPath))
	{
		UE_LOG(LogMedXRCore, Error, TEXT("Failed to write %s"), *JsonPath);
		return FString();
	}

	// CSV for quick analysis in a spreadsheet.
	TStringBuilder<4096> Csv;
	Csv << TEXT("t,type,detail,reason,value,value2,error\n");
	for (const FMedXREvent& E : Session.Events)
	{
		FString Detail = E.Detail.Replace(TEXT("\""), TEXT("\"\""));
		Csv.Appendf(TEXT("%.3f,%s,\"%s\",%s,%.4f,%.4f,%d\n"), E.T, *E.Type.ToString(), *Detail, *E.Reason.ToString(), E.Value, E.Value2, E.bError ? 1 : 0);
	}
	FFileHelper::SaveStringToFile(Csv.ToView(), *(Dir / (Session.SessionId + TEXT(".csv"))));

	return JsonPath;
}

void UMedXRSessionLogger::Deinitialize()
{
	EndSession();
	Super::Deinitialize();
}
