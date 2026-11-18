#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MedXRInteractable.generated.h"

class UMedXRInteractorComponent;
class UPrimitiveComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UMedXRInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything a hand can hover, select (grab) or poke: grabbables, dials, buttons.
 * Owns: its own response to the interactor.
 * Must not: tick. The interactor drives held updates through OnHeldUpdate, so idle interactables cost nothing.
 * Threading: all calls come from UMedXRInteractorComponent::TickComponent on the game thread.
 */
class MEDXRCORE_API IMedXRInteractable
{
	GENERATED_BODY()

public:
	/** Primitive the interactor's overlap query hits for this interactable. Null = the implementing component itself. */
	virtual UPrimitiveComponent* GetInteractionPrimitive() const { return nullptr; }

	/** Higher wins when several interactables overlap the hand. */
	virtual int32 GetInteractionPriority() const { return 0; }

	virtual bool CanSelect(const UMedXRInteractorComponent* Interactor) const { return false; }
	virtual void OnHoverBegin(UMedXRInteractorComponent* Interactor) {}
	virtual void OnHoverEnd(UMedXRInteractorComponent* Interactor) {}
	virtual void OnSelect(UMedXRInteractorComponent* Interactor) {}
	virtual void OnHeldUpdate(UMedXRInteractorComponent* Interactor, float DeltaTime) {}
	virtual void OnRelease(UMedXRInteractorComponent* Interactor) {}

	/** Poke UI: called every frame while the interactor's poke tip is near. */
	virtual bool IsPokeable() const { return false; }
	virtual void OnPokeUpdate(UMedXRInteractorComponent* Interactor, const FVector& TipWorld) {}
	virtual void OnPokeEnd(UMedXRInteractorComponent* Interactor) {}
};
