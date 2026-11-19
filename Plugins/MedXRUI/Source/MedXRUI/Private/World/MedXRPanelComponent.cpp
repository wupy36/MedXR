#include "World/MedXRPanelComponent.h"

#include "Style/MedXRStyle.h"

UMedXRPanelComponent::UMedXRPanelComponent()
{
	// Fields, not setters: the setters touch render state, which a CDO does not have.
	Space = EWidgetSpace::World;
	bDrawAtDesiredSize = true;
	BlendMode = EWidgetBlendMode::Transparent;
	BackgroundColor = FLinearColor::Transparent;
	bIsTwoSided = false;
	TimingPolicy = EWidgetTimingPolicy::RealTime;
	SetRelativeScale3D(FVector(0.1));

	PrimaryComponentTick.bTickEvenWhenPaused = true;

	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CanCharacterStepUpOn = ECB_No;
	SetCastShadow(false);
}

void UMedXRPanelComponent::OnRegister()
{
	ApplyRedrawRate();
	Super::OnRegister();
}

void UMedXRPanelComponent::SetCurved(bool bInCurved, double InArcAngleDeg)
{
	SetGeometryMode(bInCurved ? EWidgetGeometryMode::Cylinder : EWidgetGeometryMode::Plane);
	SetCylinderArcAngle(FMath::Clamp(InArcAngleDeg, 1.0, 180.0));

	if (IsRegistered())
	{
		UpdateBodySetup(true);
		RecreatePhysicsState();
		MarkRenderStateDirty();
	}
}

void UMedXRPanelComponent::SetRedrawHzOverride(float InHz)
{
	RedrawHzOverride = FMath::Max(0.f, InHz);
	ApplyRedrawRate();
}

void UMedXRPanelComponent::ApplyRedrawRate()
{
	const float Hz = RedrawHzOverride > 0.f ? RedrawHzOverride : GetDefault<UMedXRUISettings>()->PanelRedrawHz;
	SetRedrawTime(Hz > 0.f ? 1.f / Hz : 0.f);
}
