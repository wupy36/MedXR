#include "AnatomyClipPlaneActor.h"

#include "Components/StaticMeshComponent.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRInteractorComponent.h"
#include "Interaction/MedXRPawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "MedXRAnatomy.h"
#include "MedXRAnatomySettings.h"
#include "UObject/ConstructorHelpers.h"

AAnatomyClipPlaneActor::AAnatomyClipPlaneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane1m(TEXT("/Engine/BasicShapes/Plane.Plane"));

	// The plane's normal is its local +Z; the side it points to stays visible.
	Plane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plane"));
	Plane->SetStaticMesh(Plane1m.Object);
	Plane->SetRelativeScale3D(FVector(0.25, 0.25, 1.0));
	Plane->SetCastShadow(false);
	SetRootComponent(Plane);

	Grabbable = CreateDefaultSubobject<UMedXRGrabbableComponent>(TEXT("Grabbable"));
	Grabbable->Priority = 2;
}

void AAnatomyClipPlaneActor::BeginPlay()
{
	Super::BeginPlay();

	Grabbable->OnGrabbed.AddDynamic(this, &AAnatomyClipPlaneActor::HandleGrabbed);
	Grabbable->OnReleased.AddDynamic(this, &AAnatomyClipPlaneActor::HandleReleased);

	if (bFollowOffHand)
	{
		if (AMedXRPawn* Pawn = Cast<AMedXRPawn>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			if (UMedXRInteractorComponent* Left = Pawn->GetInteractor(EControllerHand::Left))
			{
				Plane->AttachToComponent(Left, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
				Plane->SetRelativeLocationAndRotation(FVector(12, 0, 0), FRotator(0, 0, 0));
				Grabbable->Deactivate();
				bClipActive = true; // a hand-mounted plane clips for the whole session
				SetActorTickEnabled(true);
			}
		}
	}
	PushToCollection(); // at rest: pushes a zero normal, so nothing is clipped until the plane is picked up
}

void AAnatomyClipPlaneActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetClipEnabled(false);
	Super::EndPlay(EndPlayReason);
}

void AAnatomyClipPlaneActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PushToCollection();
}

void AAnatomyClipPlaneActor::HandleGrabbed(UMedXRGrabbableComponent* G, UMedXRInteractorComponent* I)
{
	bClipActive = true;
	PushToCollection();
	SetActorTickEnabled(true);
}

void AAnatomyClipPlaneActor::HandleReleased(UMedXRGrabbableComponent* G, UMedXRInteractorComponent* I)
{
	bClipActive = bFollowOffHand; // let go: stop clipping (see the class comment)
	PushToCollection();
	SetActorTickEnabled(bFollowOffHand);
}

void AAnatomyClipPlaneActor::SetClipEnabled(bool bEnabled)
{
	bClipEnabled = bEnabled;
	Plane->SetVisibility(bEnabled);
	PushToCollection();
}

void AAnatomyClipPlaneActor::PushToCollection() const
{
	const UMedXRAnatomySettings* S = GetDefault<UMedXRAnatomySettings>();
	UMaterialParameterCollection* MPC = S->ClipPlaneCollection.LoadSynchronous();
	if (!MPC)
	{
		return;
	}
	// A zero normal makes dot() == 0 everywhere, i.e. nothing is clipped.
	const FVector P = Plane->GetComponentLocation();
	const FVector N = IsClipping() ? Plane->GetUpVector() : FVector::ZeroVector;
	UKismetMaterialLibrary::SetVectorParameterValue(const_cast<AAnatomyClipPlaneActor*>(this), MPC, S->PlanePointParam, FLinearColor(P.X, P.Y, P.Z, 0.f));
	UKismetMaterialLibrary::SetVectorParameterValue(const_cast<AAnatomyClipPlaneActor*>(this), MPC, S->PlaneNormalParam, FLinearColor(N.X, N.Y, N.Z, 0.f));
}
