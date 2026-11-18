#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Interaction/MedXRInteractable.h"
#include "MedXRDialComponent.generated.h"

class UMedXRDialComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMedXRDialValueChanged, UMedXRDialComponent*, Dial, float, Value);

/**
 * A knob constrained to one local axis, with detents and a mapped value range.
 * The component is the knob mesh itself; it spins about LocalAxis relative to its rest rotation.
 * Wrist rotation tops out around +/-90 deg, so the dial ratchets: release and re-grab to keep turning.
 * Owns: angle, detent snapping, value mapping. Must not: know what the value controls.
 * Threading: game thread; updates only while held (no tick).
 */
UCLASS(ClassGroup = (MedXR), meta = (BlueprintSpawnableComponent))
class MEDXRCORE_API UMedXRDialComponent : public UStaticMeshComponent, public IMedXRInteractable
{
	GENERATED_BODY()

public:
	UMedXRDialComponent();

	/** Spin axis in the knob's own (rest) frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Dial")
	FVector LocalAxis = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Dial", meta = (Units = "deg"))
	float MinAngle = -135.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Dial", meta = (Units = "deg"))
	float MaxAngle = 135.f;

	/** Number of steps across the full range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Dial", meta = (ClampMin = "1"))
	int32 Detents = 20;

	/** Output range mapped from [MinAngle, MaxAngle]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MedXR|Dial")
	FVector2D ValueRange = FVector2D(0.0, 1.0);

	UPROPERTY(BlueprintAssignable, Category = "MedXR|Dial")
	FOnMedXRDialValueChanged OnValueChanged;

	UFUNCTION(BlueprintPure, Category = "MedXR|Dial")
	float GetValue() const;

	/** Set the dial to the detent nearest Value. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Dial")
	void SetValue(float Value, bool bBroadcast = false);

	/** Reconfigure range + detents at runtime (e.g. on ventilator mode switch) and set a value. */
	UFUNCTION(BlueprintCallable, Category = "MedXR|Dial")
	void Configure(FVector2D InValueRange, int32 InDetents, float InValue);

	// IMedXRInteractable
	virtual bool CanSelect(const UMedXRInteractorComponent* Interactor) const override { return !Holder.IsValid(); }
	virtual int32 GetInteractionPriority() const override { return 10; }
	virtual void OnSelect(UMedXRInteractorComponent* Interactor) override;
	virtual void OnHeldUpdate(UMedXRInteractorComponent* Interactor, float DeltaTime) override;
	virtual void OnRelease(UMedXRInteractorComponent* Interactor) override;

protected:
	virtual void OnRegister() override;

private:
	float SnapToDetent(float RawAngle) const;
	void ApplyAngle(float NewAngle);
	FVector GetAxisWorld() const;

	float Angle = 0.f;
	float GrabAngle = 0.f;
	FQuat GrabHandRot = FQuat::Identity;
	FQuat RestRelativeRotation = FQuat::Identity;
	bool bRestCaptured = false;
	TWeakObjectPtr<UMedXRInteractorComponent> Holder;
};
