#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"

namespace MedXRCollision
{
	/**
	 * Query-only collision on the WorldDynamic object channel, which is what the interactor's overlap query looks for.
	 * Applied in code so interactables work without a project collision profile.
	 */
	inline void ConfigureInteractable(UPrimitiveComponent* Prim)
	{
		if (!Prim)
		{
			return;
		}
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Prim->SetCollisionObjectType(ECC_WorldDynamic);
		Prim->SetCollisionResponseToAllChannels(ECR_Overlap);
		Prim->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Prim->SetGenerateOverlapEvents(false);
		Prim->SetCanEverAffectNavigation(false);
	}
}
