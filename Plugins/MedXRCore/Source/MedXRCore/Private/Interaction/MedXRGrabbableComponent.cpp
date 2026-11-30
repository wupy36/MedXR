#include "Interaction/MedXRGrabbableComponent.h"

#include "Audio/MedXRAudioSubsystem.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Interaction/MedXRCollision.h"
#include "Interaction/MedXRInteractorComponent.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "Telemetry/MedXRSessionLogger.h"

UMedXRGrabbableComponent::UMedXRGrabbableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	// Plain actor components start inactive; CanSelect checks IsActive() so a grabbable can be switched off at runtime.
	bAutoActivate = true;
}

void UMedXRGrabbableComponent::OnRegister()
{
	Super::OnRegister();

	if (!UpdatedPrimitive)
	{
		if (AActor* Owner = GetOwner())
		{
			SetUpdatedPrimitive(Cast<UPrimitiveComponent>(Owner->GetRootComponent()));
		}
	}

	const UMedXRSettings* S = GetDefault<UMedXRSettings>();
	PosFilter.MinCutoff = S->OneEuroMinCutoff;
	PosFilter.Beta = S->OneEuroBeta;
	PosFilter.DCutoff = S->OneEuroDCutoff;
	RotFilter.MinCutoff = S->OneEuroRotMinCutoff;
	RotFilter.Beta = S->OneEuroRotBeta;
	RotFilter.DCutoff = S->OneEuroDCutoff;
}

void UMedXRGrabbableComponent::SetUpdatedPrimitive(UPrimitiveComponent* InPrimitive)
{
	UpdatedPrimitive = InPrimitive;
	if (UpdatedPrimitive)
	{
		UpdatedPrimitive->SetMobility(EComponentMobility::Movable);
		MedXRCollision::ConfigureInteractable(UpdatedPrimitive);
	}
}

UPrimitiveComponent* UMedXRGrabbableComponent::GetInteractionPrimitive() const
{
	return UpdatedPrimitive;
}

bool UMedXRGrabbableComponent::CanSelect(const UMedXRInteractorComponent* Interactor) const
{
	if (!UpdatedPrimitive || !IsActive())
	{
		return false;
	}
	if (bSnapped && bLockWhenSnapped)
	{
		return false;
	}
	if (Holders.Num() >= (bAllowTwoHand ? 2 : 1))
	{
		return false;
	}
	return true;
}

void UMedXRGrabbableComponent::CacheGrabOffset(const UMedXRInteractorComponent* Interactor)
{
	GrabOffset = UpdatedPrimitive->GetComponentTransform().GetRelativeTransform(Interactor->GetHandPose());
}

void UMedXRGrabbableComponent::PullToHand(const UMedXRInteractorComponent* Interactor)
{
	// Only the first ray grab brings the object in; later grabs keep it where it was left (at a distance).
	if (!UpdatedPrimitive || Holders.Num() != 1 || Holders[0].Get() != Interactor || bPulledToHand)
	{
		return;
	}
	bPulledToHand = true;
	const FVector Delta = Interactor->GetHandPose().GetLocation() - UpdatedPrimitive->Bounds.Origin;
	UpdatedPrimitive->SetWorldLocation(UpdatedPrimitive->GetComponentLocation() + Delta, false, nullptr, ETeleportType::TeleportPhysics);
	CacheGrabOffset(Interactor);
}

void UMedXRGrabbableComponent::AdjustHoldYaw(const UMedXRInteractorComponent* Interactor, float DeltaDeg)
{
	if (!UpdatedPrimitive || Holders.Num() != 1 || Holders[0].Get() != Interactor || bPrecisionActive)
	{
		return;
	}
	// Turn about the world vertical through the bounds centre, then re-express the hold in hand space.
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(DeltaDeg));
	const FTransform Obj = UpdatedPrimitive->GetComponentTransform();
	const FVector Pivot = UpdatedPrimitive->Bounds.Origin;
	FTransform Turned = Obj;
	Turned.SetRotation(Turn * Obj.GetRotation());
	Turned.SetLocation(Pivot + Turn.RotateVector(Obj.GetLocation() - Pivot));
	UpdatedPrimitive->SetWorldTransform(Turned, false, nullptr, ETeleportType::TeleportPhysics);
	CacheGrabOffset(Interactor);
}

void UMedXRGrabbableComponent::AdjustHoldDistance(const UMedXRInteractorComponent* Interactor, const FVector& WorldDelta, float MinCm, float MaxCm)
{
	if (!UpdatedPrimitive || Holders.Num() != 1 || Holders[0].Get() != Interactor || bPrecisionActive)
	{
		return;
	}
	const FTransform Hand = Interactor->GetHandPose();
	const FVector Current = UpdatedPrimitive->Bounds.Origin;
	const FVector Wanted = Current + WorldDelta;
	const double NewDist = FVector::Dist(Wanted, Hand.GetLocation());
	const double OldDist = FVector::Dist(Current, Hand.GetLocation());
	// Allow any move that heads back inside the range, so an object already outside it is not stuck.
	if ((NewDist > MaxCm && NewDist > OldDist) || (NewDist < MinCm && NewDist < OldDist))
	{
		return;
	}
	// GrabOffset is the object in hand space (object = GrabOffset * Hand), so its translation moves in hand-local axes.
	GrabOffset.AddToTranslation(Hand.InverseTransformVectorNoScale(WorldDelta));
}

void UMedXRGrabbableComponent::OnSelect(UMedXRInteractorComponent* Interactor)
{
	if (bSnapped)
	{
		Unsnap();
	}

	Holders.Add(Interactor);
	if (Holders.Num() == 1)
	{
		CacheGrabOffset(Interactor);
		bPrecisionActive = false;
	}
	else
	{
		BeginTwoHand();
	}

	if (bPlayGrabSounds)
	{
		UMedXRAudioSubsystem::PlayAt(this, MedXRCue::Grab, Interactor->GetHandPose().GetLocation(), 1.f, FMath::FRandRange(0.95f, 1.05f));
	}
	OnGrabbed.Broadcast(this, Interactor);
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("Grab"), GetNameSafe(GetOwner()), Interactor->GetActiveSourceName());
	}
}

void UMedXRGrabbableComponent::OnHeldUpdate(UMedXRInteractorComponent* Interactor, float DeltaTime)
{
	if (!UpdatedPrimitive || Holders.Num() == 0 || Holders[0].Get() != Interactor)
	{
		return; // the primary holder drives; the second hand only contributes its pose
	}

	if (Holders.Num() == 2)
	{
		const UMedXRInteractorComponent* A = Holders[0].Get();
		const UMedXRInteractorComponent* B = Holders[1].Get();
		if (A && B)
		{
			const bool bAIsLeft = A->Hand == EControllerHand::Left;
			UpdateTwoHand(bAIsLeft ? A->GetHandPose().GetLocation() : B->GetHandPose().GetLocation(),
			              bAIsLeft ? B->GetHandPose().GetLocation() : A->GetHandPose().GetLocation());
		}
		return;
	}

	UpdateOneHand(Interactor, DeltaTime);
}

void UMedXRGrabbableComponent::UpdateOneHand(UMedXRInteractorComponent* Interactor, float DeltaTime)
{
	const FTransform Hand = Interactor->GetHandPose();
	const bool bWantPrecision = bAllowPrecision && Interactor->IsPrecisionRequested();

	if (bWantPrecision && !bPrecisionActive)
	{
		bPrecisionActive = true;
		ObjAtEngage = UpdatedPrimitive->GetComponentTransform();
		PosFilter.Reset();
		RotFilter.Reset();
		HandAtEngage = PosFilter.Filter(Hand.GetLocation(), DeltaTime);
		HandRotAtEngage = RotFilter.Filter(Hand.GetRotation(), DeltaTime);
	}
	else if (!bWantPrecision && bPrecisionActive)
	{
		bPrecisionActive = false;
		CacheGrabOffset(Interactor); // no jump when leaving precision mode
	}

	FTransform Target;
	if (bPrecisionActive)
	{
		const float Scale = GetDefault<UMedXRSettings>()->PrecisionMotionScale;
		const FVector HandF = PosFilter.Filter(Hand.GetLocation(), DeltaTime);
		const FQuat HandRotF = RotFilter.Filter(Hand.GetRotation(), DeltaTime);
		const FQuat Delta = HandRotF * HandRotAtEngage.Inverse();

		Target.SetLocation(ObjAtEngage.GetLocation() + (HandF - HandAtEngage) * Scale);
		Target.SetRotation(FQuat::Slerp(FQuat::Identity, Delta, Scale) * ObjAtEngage.GetRotation());
		Target.SetScale3D(ObjAtEngage.GetScale3D());
	}
	else
	{
		Target = GrabOffset * Hand;
	}

	UpdatedPrimitive->SetWorldTransform(Target, false, nullptr, ETeleportType::TeleportPhysics);
}

void UMedXRGrabbableComponent::BeginTwoHand()
{
	const UMedXRInteractorComponent* A = Holders[0].Get();
	const UMedXRInteractorComponent* B = Holders[1].Get();
	if (!A || !B)
	{
		return;
	}
	const bool bAIsLeft = A->Hand == EControllerHand::Left;
	InitL = (bAIsLeft ? A : B)->GetHandPose().GetLocation();
	InitR = (bAIsLeft ? B : A)->GetHandPose().GetLocation();
	InitObj = UpdatedPrimitive->GetComponentTransform();
	bPrecisionActive = false;
}

void UMedXRGrabbableComponent::UpdateTwoHand(const FVector& L, const FVector& R)
{
	const FVector InitVec = InitR - InitL;
	const FVector Vec = R - L;
	if (InitVec.IsNearlyZero() || Vec.IsNearlyZero())
	{
		return;
	}
	const FVector InitMid = (InitL + InitR) * 0.5;
	const FVector Mid = (L + R) * 0.5;

	// FindBetweenNormals ignores roll about the hand-to-hand axis; fine for anatomy.
	const FQuat DeltaRot = FQuat::FindBetweenNormals(InitVec.GetSafeNormal(), Vec.GetSafeNormal());
	const float Scale = FMath::Clamp(static_cast<float>(Vec.Size() / InitVec.Size()), MinScale, MaxScale);

	FTransform T;
	T.SetRotation(DeltaRot * InitObj.GetRotation());
	T.SetScale3D(InitObj.GetScale3D() * Scale);
	T.SetLocation(Mid + DeltaRot.RotateVector((InitObj.GetLocation() - InitMid) * Scale));
	if (UpdatedPrimitive)
	{
		UpdatedPrimitive->SetWorldTransform(T, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UMedXRGrabbableComponent::OnRelease(UMedXRInteractorComponent* Interactor)
{
	Holders.RemoveAll([Interactor](const TWeakObjectPtr<UMedXRInteractorComponent>& H) { return !H.IsValid() || H.Get() == Interactor; });

	if (Holders.Num() == 1)
	{
		CacheGrabOffset(Holders[0].Get()); // second hand let go: continue one-handed without a jump
		return;
	}

	bPrecisionActive = false;
	OnReleased.Broadcast(this, Interactor);
	const FName Cue = EvaluateSnapOnRelease();
	if (bPlayGrabSounds && UpdatedPrimitive)
	{
		UMedXRAudioSubsystem::PlayAt(this, Cue, UpdatedPrimitive->Bounds.Origin, 1.f, Cue == MedXRCue::Release ? FMath::FRandRange(0.95f, 1.05f) : 1.f);
	}
}

FName UMedXRGrabbableComponent::EvaluateSnapOnRelease()
{
	if (!SnapTarget || !UpdatedPrimitive || SnapTarget->IsOccupied())
	{
		return MedXRCue::Release;
	}

	const FMedXRSnapResult R = SnapTarget->Evaluate(UpdatedPrimitive->GetComponentTransform());
	FName Cue = MedXRCue::Release;
	if (R.bWithinTolerance)
	{
		SnapTarget->Commit(UpdatedPrimitive);
		bSnapped = true;
		Cue = MedXRCue::SnapSuccess;
	}
	else if (R.PosErrMm < SnapTarget->PosToleranceMm * NearMissToleranceMultiple)
	{
		Cue = MedXRCue::SnapMiss; // close to the target but not lined up; a drop elsewhere is just a release
	}

	UE_LOG(LogMedXRCore, Verbose, TEXT("Snap %s: pos %.2f mm, rot %.2f deg -> %s"), *GetNameSafe(GetOwner()), R.PosErrMm, R.RotErrDeg, R.bWithinTolerance ? TEXT("snapped") : TEXT("missed"));
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("SnapAttempt"), GetNameSafe(GetOwner()), R.bWithinTolerance ? FName(TEXT("Pass")) : FName(TEXT("Fail")), R.PosErrMm, R.RotErrDeg);
	}
	OnSnapEvaluated.Broadcast(this, R.bWithinTolerance, R.PosErrMm, R.RotErrDeg);
	return Cue;
}

void UMedXRGrabbableComponent::SnapNow()
{
	if (SnapTarget && UpdatedPrimitive && !SnapTarget->IsOccupied())
	{
		SnapTarget->Commit(UpdatedPrimitive);
		bSnapped = true;
		OnSnapEvaluated.Broadcast(this, true, 0.f, 0.f);
	}
}

void UMedXRGrabbableComponent::Unsnap()
{
	bSnapped = false;
	if (SnapTarget)
	{
		SnapTarget->ClearOccupant();
	}
	if (UpdatedPrimitive)
	{
		UpdatedPrimitive->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}
	OnUnsnapped.Broadcast(this);
}
