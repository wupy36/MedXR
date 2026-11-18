#include "Interaction/MedXRSnapTargetComponent.h"

#include "Components/PrimitiveComponent.h"

FMedXRSnapResult UMedXRSnapTargetComponent::Evaluate(const FTransform& PartWorld) const
{
	const USceneComponent* Parent = GetAttachParent();
	const FTransform RootWorld = Parent ? Parent->GetComponentTransform() : FTransform::Identity;
	const FTransform TargetRelative = Parent ? GetRelativeTransform() : GetComponentTransform();
	return MedXRSnapMath::Evaluate(PartWorld, RootWorld, TargetRelative, PosToleranceMm, RotToleranceDeg);
}

bool UMedXRSnapTargetComponent::EvaluateBP(const FTransform& PartWorld, float& OutPosErrMm, float& OutRotErrDeg) const
{
	const FMedXRSnapResult R = Evaluate(PartWorld);
	OutPosErrMm = R.PosErrMm;
	OutRotErrDeg = R.RotErrDeg;
	return R.bWithinTolerance;
}

void UMedXRSnapTargetComponent::Commit(UPrimitiveComponent* Part)
{
	if (!ensureMsgf(Part, TEXT("Snap commit with null part")))
	{
		return;
	}
	Part->AttachToComponent(this, FAttachmentTransformRules::KeepWorldTransform);
	Part->SetRelativeTransform(FTransform(FQuat::Identity, FVector::ZeroVector, SnappedScale), false, nullptr, ETeleportType::TeleportPhysics);
	Occupant = Part;
}
