#include "Interaction/MedXRDialComponent.h"

#include "Audio/MedXRAudioSubsystem.h"

#include "Interaction/MedXRCollision.h"
#include "Interaction/MedXRInteractorComponent.h"

UMedXRDialComponent::UMedXRDialComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
}

void UMedXRDialComponent::OnRegister()
{
	Super::OnRegister();
	if (!bRestCaptured)
	{
		RestRelativeRotation = GetRelativeRotation().Quaternion();
		bRestCaptured = true;
	}
	MedXRCollision::ConfigureInteractable(this);
}

FVector UMedXRDialComponent::GetAxisWorld() const
{
	const FQuat ParentRot = GetAttachParent() ? GetAttachParent()->GetComponentQuat() : FQuat::Identity;
	return (ParentRot * RestRelativeRotation).RotateVector(LocalAxis.GetSafeNormal());
}

float UMedXRDialComponent::SnapToDetent(float RawAngle) const
{
	const float Clamped = FMath::Clamp(RawAngle, MinAngle, MaxAngle);
	const float Step = (MaxAngle - MinAngle) / static_cast<float>(FMath::Max(1, Detents));
	return MinAngle + FMath::RoundToFloat((Clamped - MinAngle) / Step) * Step;
}

void UMedXRDialComponent::ApplyAngle(float NewAngle)
{
	Angle = NewAngle;
	const FQuat Spin(LocalAxis.GetSafeNormal(), FMath::DegreesToRadians(Angle));
	SetRelativeRotation(RestRelativeRotation * Spin);
}

float UMedXRDialComponent::GetValue() const
{
	return static_cast<float>(FMath::GetMappedRangeValueClamped(FVector2D(MinAngle, MaxAngle), ValueRange, static_cast<double>(Angle)));
}

void UMedXRDialComponent::SetValue(float Value, bool bBroadcast)
{
	const float Raw = static_cast<float>(FMath::GetMappedRangeValueClamped(ValueRange, FVector2D(MinAngle, MaxAngle), static_cast<double>(Value)));
	ApplyAngle(SnapToDetent(Raw));
	if (bBroadcast)
	{
		OnValueChanged.Broadcast(this, GetValue());
	}
}

void UMedXRDialComponent::Configure(FVector2D InValueRange, int32 InDetents, float InValue)
{
	ValueRange = InValueRange;
	Detents = FMath::Max(1, InDetents);
	SetValue(InValue, false);
}

void UMedXRDialComponent::OnSelect(UMedXRInteractorComponent* Interactor)
{
	Holder = Interactor;
	GrabHandRot = Interactor->GetHandPose().GetRotation();
	GrabAngle = Angle;
}

void UMedXRDialComponent::OnHeldUpdate(UMedXRInteractorComponent* Interactor, float DeltaTime)
{
	const FVector AxisW = GetAxisWorld();
	const float DeltaDeg = FMath::RadiansToDegrees((Interactor->GetHandPose().GetRotation() * GrabHandRot.Inverse()).GetTwistAngle(AxisW));
	const float Snapped = SnapToDetent(GrabAngle + DeltaDeg);

	if (!FMath::IsNearlyEqual(Snapped, Angle, 1e-3f))
	{
		ApplyAngle(Snapped);
		OnValueChanged.Broadcast(this, GetValue());
		Interactor->PlayHapticTick(); // short, low amplitude
		UMedXRAudioSubsystem::PlayAt(this, MedXRCue::DialTick, GetComponentLocation(), 1.f, FMath::FRandRange(0.94f, 1.06f));
	}
}

void UMedXRDialComponent::OnRelease(UMedXRInteractorComponent* Interactor)
{
	Holder.Reset();
}
