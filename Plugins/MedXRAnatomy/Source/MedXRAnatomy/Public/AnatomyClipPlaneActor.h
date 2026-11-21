#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnatomyClipPlaneActor.generated.h"

class UMedXRGrabbableComponent;
class UMedXRInteractorComponent;
class UStaticMeshComponent;

/**
 * Hand-held clipping plane. Writes its point + normal into a Material Parameter Collection that the anatomy
 * part material reads (dot(WorldPos - P, N) < 0 -> masked out).
 * Clips only while held or while following the off hand; a plane at rest (or on the table) never clips, so it cannot hide
 * the parts on the tray. Release clears it: the plane is a hand tool, and a resting plane at an arbitrary height would
 * hide parts unpredictably. Use bFollowOffHand for a cross-section that stays on while both hands work.
 * Ticks only while held or while following the off hand; idle cost is zero.
 * Owns: the MPC values. Must not: touch part materials directly.
 */
UCLASS()
class MEDXRANATOMY_API AAnatomyClipPlaneActor : public AActor
{
	GENERATED_BODY()

public:
	AAnatomyClipPlaneActor();

	/** Attach to the left (off) hand at BeginPlay instead of being picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Clip")
	bool bFollowOffHand = false;

	/** Master switch (also shows/hides the plane). Even when enabled, it clips only while held or following the off hand. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Clip")
	void SetClipEnabled(bool bEnabled);

	/** True when the plane is currently clipping (enabled and held or following the off hand). */
	UFUNCTION(BlueprintPure, Category = "MedXR|Clip")
	bool IsClipping() const { return bClipEnabled && bClipActive; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void PushToCollection() const;

	UFUNCTION() void HandleGrabbed(UMedXRGrabbableComponent* G, UMedXRInteractorComponent* I);
	UFUNCTION() void HandleReleased(UMedXRGrabbableComponent* G, UMedXRInteractorComponent* I);

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UStaticMeshComponent> Plane;

	UPROPERTY(VisibleAnywhere, Category = "MedXR")
	TObjectPtr<UMedXRGrabbableComponent> Grabbable;

	bool bClipEnabled = true;

	/** Held, or attached to the off hand. False at rest, so a placed plane never clips. */
	bool bClipActive = false;
};
