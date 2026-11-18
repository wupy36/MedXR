#include "AnatomyAssemblyDefinition.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/DataValidation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnatomyValidatorTest, "MedXR.Anatomy.ValidatorFlagsBadSets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAnatomyValidatorTest::RunTest(const FString&)
{
	UAnatomyAssemblyDefinition* Def = NewObject<UAnatomyAssemblyDefinition>();

	{
		FDataValidationContext Ctx;
		TestEqual(TEXT("empty set is invalid"), Def->IsDataValid(Ctx), EDataValidationResult::Invalid);
	}

	FAnatomyPartDef A;
	A.Label = FText::FromString(TEXT("L1"));
	FAnatomyPartDef B = A; // duplicate label, both missing meshes
	Def->Parts = { A, B };

	FDataValidationContext Ctx;
	TestEqual(TEXT("duplicate labels + missing meshes are invalid"), Def->IsDataValid(Ctx), EDataValidationResult::Invalid);
	TestTrue(TEXT("reports at least three problems (2 missing meshes + 1 duplicate)"), Ctx.GetNumErrors() >= 3);
	return true;
}

#endif
