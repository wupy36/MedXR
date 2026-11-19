#include "Interaction/MedXRInteractorComponent.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/MedXRInputSource.h"
#include "Interaction/MedXRInteractable.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "MedXRCore.h"
#include "MedXRSettings.h"
#include "TimerManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetInteractionComponent.h"
#include "InputCoreTypes.h"
#include "Training/MedXRTrainingSubsystem.h"

UMedXRInteractorComponent::UMedXRInteractorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PrimaryComponentTick.bTickEvenWhenPaused = true; // the UI pointer must work while the wrist menu pauses the game
}

void UMedXRInteractorComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UMedXRInteractorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseWidgetPress();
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
		ReleaseWidgetPress();
		if (UStaticMeshComponent* Ray = RayVisual.Get())
		{
			Ray->SetVisibility(false);
		}
		return;
	}

	SetWorldLocationAndRotation(State.Pose.GetLocation(), State.Pose.GetRotation());

	// While paused (wrist menu open) only the UI pointer and bWorksWhilePaused buttons work; the scene stays frozen.
	const UWorld* World = GetWorld();
	if (World && World->IsPaused())
	{
		UpdatePoke(/*bPausedOnly*/ true);
		UpdateWidgetPointer();
		bool bPressed = false, bReleased = false;
		UpdateGrabEdges(bPressed, bReleased);
		if (bPressed && IsPointingAtWidget())
		{
			WidgetPointer->PressPointerKey(EKeys::LeftMouseButton);
			bWidgetPressed = true;
			PlayHaptic(GetDefault<UMedXRSettings>()->HapticUIPressAmplitude, GetDefault<UMedXRSettings>()->HapticGrabDuration);
		}
		else if (bReleased)
		{
			ReleaseWidgetPress();
		}
		return;
	}

	UpdatePoke();
	UpdateHover();
	UpdateWidgetPointer();
	UpdateSelect(DeltaTime);
}

void UMedXRInteractorComponent::SetWidgetPointer(UWidgetInteractionComponent* InPointer, UStaticMeshComponent* InRayVisual)
{
	WidgetPointer = InPointer;
	RayVisual = InRayVisual;
	if (InPointer)
	{
		// The pointer traces in its own tick, so it must run after this component has moved to the hand.
		InPointer->AddTickPrerequisiteComponent(this);
		InPointer->PrimaryComponentTick.bTickEvenWhenPaused = true;
	}
	if (InRayVisual)
	{
		InRayVisual->SetVisibility(false);
	}
}

bool UMedXRInteractorComponent::IsPointingAtWidget() const
{
	const UWidgetInteractionComponent* Pointer = WidgetPointer.Get();
	return Pointer && Pointer->IsOverInteractableWidget();
}

void UMedXRInteractorComponent::UpdateWidgetPointer()
{
	UWidgetInteractionComponent* Pointer = WidgetPointer.Get();
	if (!Pointer)
	{
		return;
	}

	// A held object or a 3D interactable in reach owns the hand; the ray stays out of the way.
	const bool bHandBusy = HeldObject.IsValid() || HoveredObject.IsValid();
	Pointer->bEnableHitTesting = !bHandBusy;

	const bool bOverPanel = !bHandBusy && Pointer->IsOverHitTestVisibleWidget();
	if (UStaticMeshComponent* Ray = RayVisual.Get())
	{
		Ray->SetVisibility(bOverPanel);
		if (bOverPanel)
		{
			const float Length = FMath::Max(1.f, static_cast<float>(Pointer->GetLastHitResult().Distance));
			const float Thickness = GetDefault<UMedXRSettings>()->PointerRayThicknessCm / 100.f;
			// Basic-shape cylinder: 100 units tall along its Z, centred. The visual is rotated so Z runs along +X.
			Ray->SetRelativeScale3D(FVector(Thickness, Thickness, Length / 100.f));
			Ray->SetRelativeLocation(FVector(Length * 0.5f, 0.f, 0.f));
		}
	}

	const bool bOverInteractable = !bHandBusy && Pointer->IsOverInteractableWidget();
	if (bOverInteractable && !bWasOverInteractableWidget)
	{
		PlayHaptic(GetDefault<UMedXRSettings>()->HapticUIHoverAmplitude, GetDefault<UMedXRSettings>()->HapticTickDuration);
	}
	bWasOverInteractableWidget = bOverInteractable;
}

void UMedXRInteractorComponent::UpdateGrabEdges(bool& bOutPressed, bool& bOutReleased)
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
	bOutPressed = bGrabDown && !bWasDown;
	bOutReleased = !bGrabDown && bWasDown;
}

void UMedXRInteractorComponent::ReleaseWidgetPress()
{
	if (bWidgetPressed)
	{
		bWidgetPressed = false;
		if (UWidgetInteractionComponent* Pointer = WidgetPointer.Get())
		{
			Pointer->ReleasePointerKey(EKeys::LeftMouseButton);
		}
	}
}

float UMedXRInteractorComponent::GetHapticScale() const
{
	const UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this);
	return Training ? Training->GetComfort().GetHapticScale() : 1.f;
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

IMedXRInteractable* UMedXRInteractorComponent::FindBestInteractable(const FVector& Center, float Radius, bool bPokeables, bool bPausedOnly) const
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
	if (!bPokeables)
	{
		// Never grab parts of ourselves. Pokes must see the owner: the wrist buttons live on the pawn.
		Params.AddIgnoredActor(GetOwner());
	}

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
		if (bPokeables)
		{
			UObject* AsObject = Cast<UObject>(I);
			// Buttons riding on this same hand (the wrist menu): only the other hand can press them.
			if (const USceneComponent* AsScene = Cast<USceneComponent>(AsObject); AsScene && AsScene->IsAttachedTo(this))
			{
				continue;
			}
			if (bPausedOnly)
			{
				const UMedXRPokeButtonComponent* Button = Cast<UMedXRPokeButtonComponent>(AsObject);
				if (!Button || !Button->bWorksWhilePaused)
				{
					continue;
				}
			}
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
	bool bPressed = false, bReleased = false;
	UpdateGrabEdges(bPressed, bReleased);

	if (bPressed)
	{
		IMedXRInteractable* Target = AsInteractable(HoveredObject);
		if (Target && Target->CanSelect(this))
		{
			Target->OnHoverEnd(this);
			HeldObject = HoveredObject;
			HoveredObject.Reset();
			Target->OnSelect(this);
			PlayHapticGrab();
		}
		else if (IsPointingAtWidget())
		{
			WidgetPointer->PressPointerKey(EKeys::LeftMouseButton);
			bWidgetPressed = true;
			PlayHaptic(GetDefault<UMedXRSettings>()->HapticUIPressAmplitude, GetDefault<UMedXRSettings>()->HapticGrabDuration);
		}
	}
	else if (bReleased)
	{
		ReleaseWidgetPress();
		ForceRelease();
	}

	if (IMedXRInteractable* Held = AsInteractable(HeldObject))
	{
		Held->OnHeldUpdate(this, DeltaTime);
	}
}

void UMedXRInteractorComponent::UpdatePoke(bool bPausedOnly)
{
	IMedXRInteractable* NewPoke = FindBestInteractable(State.PokeTip, GetDefault<UMedXRSettings>()->PokeRadiusCm, true, bPausedOnly);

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

	const float Scaled = FMath::Clamp(Amplitude * GetHapticScale(), 0.f, 1.f);
	if (Scaled <= 0.f)
	{
		return;
	}
	PC->SetHapticsByValue(Frequency, Scaled, Hand);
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
