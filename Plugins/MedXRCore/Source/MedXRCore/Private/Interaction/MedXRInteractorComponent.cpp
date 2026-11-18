#include "Interaction/MedXRInteractorComponent.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/MedXRInputSource.h"
#include "Interaction/MedXRInteractable.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "TimerManager.h"

UMedXRInteractorComponent::UMedXRInteractorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UMedXRInteractorComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UMedXRInteractorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ForceRelease();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HapticStopTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UMedXRInteractorComponent::SetInputSources(const IMedXRInputSource* InControllerSource, const IMedXRInputSource* InHandSource)
{
	ControllerSource = InControllerSource;
	HandSource = InHandSource;
}

bool UMedXRInteractorComponent::IsPrecisionRequested() const
{
	const float T = GetDefault<UMedXRSettings>()->SelectPressThreshold;
	return State.Select >= T && State.Grip >= T;
}

void UMedXRInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	PollInput();
	if (!State.bTracked)
	{
		return;
	}

	SetWorldLocationAndRotation(State.Pose.GetLocation(), State.Pose.GetRotation());
	UpdatePoke();
	UpdateHover();
	UpdateSelect(DeltaTime);
}

void UMedXRInteractorComponent::PollInput()
{
	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();

	FMedXRHandState NewState;
	const IMedXRInputSource* Used = nullptr;

	if (Settings->bPreferHandTracking && HandSource && HandSource->Poll(Hand, NewState))
	{
		Used = HandSource;
	}
	else if (ControllerSource && ControllerSource->Poll(Hand, NewState))
	{
		Used = ControllerSource;
	}
	else if (!Settings->bPreferHandTracking && HandSource && HandSource->Poll(Hand, NewState))
	{
		Used = HandSource;
	}

	const FName NewName = Used ? Used->GetSourceName() : NAME_None;
	if (NewName != ActiveSourceName)
	{
		UE_LOG(LogMedXRCore, Log, TEXT("%s hand input source: %s -> %s"),
			Hand == EControllerHand::Left ? TEXT("Left") : TEXT("Right"), *ActiveSourceName.ToString(), *NewName.ToString());
		ActiveSourceName = NewName;
		OnInputSourceChanged.Broadcast(this, NewName);
	}

	State = NewState;
	if (!State.bTracked && HeldObject.IsValid())
	{
		// Losing tracking mid-grab: release rather than leave the object stuck to a stale pose.
		ForceRelease();
	}
}

IMedXRInteractable* UMedXRInteractorComponent::AsInteractable(const TWeakObjectPtr<UObject>& Obj)
{
	UObject* O = Obj.Get();
	return O ? Cast<IMedXRInteractable>(O) : nullptr;
}

IMedXRInteractable* UMedXRInteractorComponent::ResolveInteractable(UPrimitiveComponent* Hit, bool bPokeables)
{
	if (!Hit)
	{
		return nullptr;
	}

	if (IMedXRInteractable* Direct = Cast<IMedXRInteractable>(Hit))
	{
		return Direct->IsPokeable() == bPokeables ? Direct : nullptr;
	}

	// Actor components (e.g. grabbables) declare which primitive they own.
	if (AActor* Owner = Hit->GetOwner())
	{
		for (UActorComponent* Comp : Owner->GetComponents())
		{
			IMedXRInteractable* I = Cast<IMedXRInteractable>(Comp);
			if (I && I->IsPokeable() == bPokeables && I->GetInteractionPrimitive() == Hit)
			{
				return I;
			}
		}
	}
	return nullptr;
}

IMedXRInteractable* UMedXRInteractorComponent::FindBestInteractable(const FVector& Center, float Radius, bool bPokeables) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MedXRInteractorHover), false);
	Params.AddIgnoredActor(GetOwner());

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(Radius), Params);

	IMedXRInteractable* Best = nullptr;
	int32 BestPriority = MIN_int32;
	float BestDist = TNumericLimits<float>::Max();

	for (const FOverlapResult& O : Overlaps)
	{
		UPrimitiveComponent* Prim = O.GetComponent();
		IMedXRInteractable* I = ResolveInteractable(Prim, bPokeables);
		if (!I || (!bPokeables && !I->CanSelect(this)))
		{
			continue;
		}

		FVector Closest;
		float Dist = Prim->GetClosestPointOnCollision(Center, Closest);
		if (Dist < 0.f)
		{
			Dist = static_cast<float>(FVector::Dist(Center, Prim->Bounds.Origin));
		}

		const int32 Priority = I->GetInteractionPriority();
		if (Priority > BestPriority || (Priority == BestPriority && Dist < BestDist))
		{
			Best = I;
			BestPriority = Priority;
			BestDist = Dist;
		}
	}
	return Best;
}

void UMedXRInteractorComponent::UpdateHover()
{
	if (HeldObject.IsValid())
	{
		return;
	}

	IMedXRInteractable* NewHover = FindBestInteractable(State.Pose.GetLocation(), GetDefault<UMedXRSettings>()->HoverRadiusCm, false);
	UObject* NewHoverObj = NewHover ? Cast<UObject>(NewHover) : nullptr;

	if (NewHoverObj != HoveredObject.Get())
	{
		if (IMedXRInteractable* Old = AsInteractable(HoveredObject))
		{
			Old->OnHoverEnd(this);
		}
		HoveredObject = NewHoverObj;
		if (NewHover)
		{
			NewHover->OnHoverBegin(this);
		}
	}
}

void UMedXRInteractorComponent::UpdateSelect(float DeltaTime)
{
	const UMedXRSettings* Settings = GetDefault<UMedXRSettings>();
	const float Grab = GetGrabValue();

	const bool bWasDown = bGrabDown;
	if (!bGrabDown && Grab >= Settings->SelectPressThreshold)
	{
		bGrabDown = true;
	}
	else if (bGrabDown && Grab <= Settings->SelectReleaseThreshold)
	{
		bGrabDown = false;
	}

	if (bGrabDown && !bWasDown)
	{
		if (IMedXRInteractable* Target = AsInteractable(HoveredObject))
		{
			if (Target->CanSelect(this))
			{
				Target->OnHoverEnd(this);
				HeldObject = HoveredObject;
				HoveredObject.Reset();
				Target->OnSelect(this);
				PlayHapticGrab();
			}
		}
	}
	else if (!bGrabDown && bWasDown)
	{
		ForceRelease();
	}

	if (IMedXRInteractable* Held = AsInteractable(HeldObject))
	{
		Held->OnHeldUpdate(this, DeltaTime);
	}
}

void UMedXRInteractorComponent::UpdatePoke()
{
	IMedXRInteractable* NewPoke = FindBestInteractable(State.PokeTip, GetDefault<UMedXRSettings>()->PokeRadiusCm, true);

	// Ignore buttons riding on this same hand (e.g. the wrist menu): only the other hand can press them.
	if (NewPoke)
	{
		if (const USceneComponent* AsScene = Cast<USceneComponent>(Cast<UObject>(NewPoke)))
		{
			if (AsScene->IsAttachedTo(this))
			{
				NewPoke = nullptr;
			}
		}
	}

	UObject* NewPokeObj = NewPoke ? Cast<UObject>(NewPoke) : nullptr;
	if (NewPokeObj != PokedObject.Get())
	{
		if (IMedXRInteractable* Old = AsInteractable(PokedObject))
		{
			Old->OnPokeEnd(this);
		}
		PokedObject = NewPokeObj;
	}

	if (NewPoke)
	{
		NewPoke->OnPokeUpdate(this, State.PokeTip);
	}
}

void UMedXRInteractorComponent::ForceRelease()
{
	if (IMedXRInteractable* Held = AsInteractable(HeldObject))
	{
		HeldObject.Reset();
		Held->OnRelease(this);
	}
	HeldObject.Reset();
	bGrabDown = false;
}

APlayerController* UMedXRInteractorComponent::GetPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

void UMedXRInteractorComponent::PlayHaptic(float Amplitude, float DurationSeconds, float Frequency)
{
	APlayerController* PC = GetPlayerController();
	UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}

	PC->SetHapticsByValue(Frequency, FMath::Clamp(Amplitude, 0.f, 1.f), Hand);
	World->GetTimerManager().SetTimer(HapticStopTimer, this, &UMedXRInteractorComponent::StopHaptics, FMath::Max(DurationSeconds, 0.005f), false);
}

void UMedXRInteractorComponent::StopHaptics()
{
	if (APlayerController* PC = GetPlayerController())
	{
		PC->SetHapticsByValue(0.f, 0.f, Hand);
	}
}

void UMedXRInteractorComponent::PlayHapticTick()
{
	const UMedXRSettings* S = GetDefault<UMedXRSettings>();
	PlayHaptic(S->HapticTickAmplitude, S->HapticTickDuration);
}

void UMedXRInteractorComponent::PlayHapticGrab()
{
	const UMedXRSettings* S = GetDefault<UMedXRSettings>();
	PlayHaptic(S->HapticGrabAmplitude, S->HapticGrabDuration);
}
