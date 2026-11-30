#include "Interaction/MedXRPokeButtonComponent.h"

#include "Audio/MedXRAudioSubsystem.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Interaction/MedXRCollision.h"
#include "Interaction/MedXRInteractorComponent.h"

UMedXRPokeButtonComponent::UMedXRPokeButtonComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
}

void UMedXRPokeButtonComponent::OnRegister()
{
	Super::OnRegister();
	MedXRCollision::ConfigureInteractable(this);
}

float UMedXRPokeButtonComponent::ComputeDepth(const FVector& TipWorld) const
{
	// Surface = component origin pushed out along the face normal by the mesh's half-extent on that axis.
	const FTransform& T = GetComponentTransform();
	const FVector AxisLocal = OutwardAxisLocal.GetSafeNormal();
	float HalfLocal = 0.f;
	if (const UStaticMesh* Mesh = GetStaticMesh())
	{
		const FBoxSphereBounds B = Mesh->GetBounds();
		HalfLocal = static_cast<float>(FMath::Abs(FVector::DotProduct(B.BoxExtent, AxisLocal.GetAbs())) + FVector::DotProduct(B.Origin, AxisLocal));
	}
	const FVector SurfaceWorld = T.TransformPosition(AxisLocal * HalfLocal);
	const FVector NormalWorld = T.TransformVectorNoScale(AxisLocal).GetSafeNormal();
	return static_cast<float>(FVector::DotProduct(SurfaceWorld - TipWorld, NormalWorld)); // > 0 means behind the surface
}

void UMedXRPokeButtonComponent::OnPokeUpdate(UMedXRInteractorComponent* Interactor, const FVector& TipWorld)
{
	const float Depth = ComputeDepth(TipWorld);

	if (Depth < 0.f)
	{
		bArmed = true; // approached from the front
	}

	if (!bPressed && bArmed && Depth >= PressDepthCm)
	{
		bPressed = true;
		const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
		if (LastPressTime < 0.0 || Now - LastPressTime >= CooldownSeconds)
		{
			LastPressTime = Now;
			if (Interactor)
			{
				Interactor->PlayHapticGrab();
			}
			Press();
		}
	}
	else if (bPressed && Depth <= ReleaseDepthCm)
	{
		bPressed = false;
	}
}

void UMedXRPokeButtonComponent::OnPokeEnd(UMedXRInteractorComponent* Interactor)
{
	bPressed = false;
	bArmed = false;
}

void UMedXRPokeButtonComponent::Press()
{
	if (bToggle)
	{
		bToggledOn = !bToggledOn;
	}
	UMedXRAudioSubsystem::PlayAt(this, MedXRCue::UIPress, GetComponentLocation());
	OnPressed.Broadcast(this);
}
