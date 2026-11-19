#include "Training/MedXRModuleDef.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "MedXRModuleDef"

const FPrimaryAssetType UMedXRModuleDef::PrimaryAssetType(TEXT("MedXRModule"));

#if WITH_EDITOR
EDataValidationResult UMedXRModuleDef::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoName", "Module has no DisplayName."));
		Result = EDataValidationResult::Invalid;
	}
	if (!bLocked && Level.IsNull())
	{
		Context.AddError(LOCTEXT("NoLevel", "An unlocked module needs a Level."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
