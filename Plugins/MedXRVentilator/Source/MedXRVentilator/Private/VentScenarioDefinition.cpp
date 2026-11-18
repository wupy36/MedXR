#include "VentScenarioDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "MedXRVentScenario"

EDataValidationResult UVentScenarioDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	float PrevTime = -1.f;
	for (int32 i = 0; i < Events.Num(); ++i)
	{
		const FVentScenarioEvent& E = Events[i];
		if (E.TimeSeconds < PrevTime)
		{
			Context.AddError(FText::Format(LOCTEXT("OutOfOrder", "Event {0} happens before the event above it. Put events in time order."), i + 1));
			Result = EDataValidationResult::Invalid;
		}
		if (E.Type == EVentScenarioEventType::SetCompliance && E.Value < 1.f)
		{
			Context.AddError(FText::Format(LOCTEXT("BadCompliance", "Event {0}: compliance must be at least 1 mL/cmH2O."), i + 1));
			Result = EDataValidationResult::Invalid;
		}
		if (E.Type == EVentScenarioEventType::SetLeakFraction && (E.Value < 0.f || E.Value > 1.f))
		{
			Context.AddError(FText::Format(LOCTEXT("BadLeak", "Event {0}: leak must be between 0 and 1."), i + 1));
			Result = EDataValidationResult::Invalid;
		}
		PrevTime = E.TimeSeconds;
	}

	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif
