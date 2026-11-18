#include "AnatomyAssemblyDefinition.h"

#include "Engine/StaticMesh.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "MedXRAnatomyValidation"

int32 UAnatomyAssemblyDefinition::CountTriangles() const
{
	int32 Total = 0;
	for (const FAnatomyPartDef& P : Parts)
	{
		if (P.Mesh)
		{
			Total += P.Mesh->GetNumTriangles(0);
		}
	}
	return Total;
}

#if WITH_EDITOR
EDataValidationResult UAnatomyAssemblyDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FText& Msg)
	{
		Context.AddError(Msg);
		Result = EDataValidationResult::Invalid;
	};

	if (Parts.Num() == 0)
	{
		Fail(LOCTEXT("NoParts", "This anatomy set has no parts. Run the importer on a folder that contains the part files."));
	}

	TSet<FString> Labels;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		const FAnatomyPartDef& P = Parts[i];
		const FText Name = P.Label.IsEmpty() ? FText::Format(LOCTEXT("Unnamed", "Part {0}"), i + 1) : P.Label;

		if (!P.Mesh)
		{
			Fail(FText::Format(LOCTEXT("NoMesh", "\"{0}\" has no 3D model. Re-import it, or pick its mesh in the Parts list."), Name));
		}
		if (P.Label.IsEmpty())
		{
			Fail(FText::Format(LOCTEXT("NoLabel", "Part {0} has no name. Learners see this name, so give it one (e.g. \"L3 vertebra\")."), i + 1));
		}
		else
		{
			bool bDup = false;
			Labels.Add(P.Label.ToString(), &bDup);
			if (bDup)
			{
				Fail(FText::Format(LOCTEXT("DupLabel", "Two parts are both called \"{0}\". Each part needs a different name."), Name));
			}
		}
		if (P.PosToleranceMm < 0.5f)
		{
			Context.AddWarning(FText::Format(LOCTEXT("TightPos", "\"{0}\": a position tolerance under 0.5 mm is tighter than headset tracking can achieve."), Name));
		}
		if (P.RotToleranceDeg < 2.f)
		{
			Context.AddWarning(FText::Format(LOCTEXT("TightRot", "\"{0}\": a rotation tolerance under 2 degrees will be very hard to hit in a headset."), Name));
		}
	}

	const int32 Tris = CountTriangles();
	if (Tris > MaxTrianglesTotal)
	{
		Fail(FText::Format(LOCTEXT("OverBudget",
			"This set has {0} triangles, but the headset budget for this station is {1}. "
			"Re-run tools/prep_parts.py with a lower triangle budget per part, or remove parts."),
			FText::AsNumber(Tris), FText::AsNumber(MaxTrianglesTotal)));
	}

	if (Attribution.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoAttribution", "No attribution entered. Open datasets (e.g. CC BY-SA) require crediting the source."));
	}

	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
