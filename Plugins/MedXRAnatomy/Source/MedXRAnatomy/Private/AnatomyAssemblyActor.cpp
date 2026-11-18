#include "AnatomyAssemblyActor.h"

#include "AnatomyAssemblyDefinition.h"
#include "AnatomyPartActor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRPawn.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "MedXRAnatomy.h"
#include "MedXRAnatomySettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "UObject/ConstructorHelpers.h"

AAnatomyAssemblyActor::AAnatomyAssemblyActor()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Root is the grab handle: a query-only box around the base plate.
	AssemblyRoot = CreateDefaultSubobject<UBoxComponent>(TEXT("AssemblyRoot"));
	AssemblyRoot->SetBoxExtent(FVector(15, 15, 2));
	AssemblyRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(AssemblyRoot);

	BasePlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasePlate"));
	BasePlate->SetupAttachment(AssemblyRoot);
	BasePlate->SetStaticMesh(Cube.Object);
	BasePlate->SetRelativeScale3D(FVector(0.3, 0.3, 0.02));
	BasePlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BasePlate->SetCastShadow(false);

	Tray = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tray"));
	Tray->SetupAttachment(AssemblyRoot);
	Tray->SetStaticMesh(Cube.Object);
	Tray->SetRelativeLocation(TrayOffset - FVector(0, 0, 1.5));
	Tray->SetRelativeScale3D(FVector(0.4, 0.4, 0.02));
	Tray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tray->SetCastShadow(false);
	Tray->SetAbsolute(false, false, true); // tray does not grow when the model is scaled

	Handle = CreateDefaultSubobject<UMedXRGrabbableComponent>(TEXT("Handle"));
	Handle->bAllowTwoHand = true;
	Handle->Priority = 0;

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(AssemblyRoot);
	StatusText->SetRelativeLocation(FVector(18, 0, 20));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(2.f);
	StatusText->SetAbsolute(false, false, true);
}

void AAnatomyAssemblyActor::BeginPlay()
{
	Super::BeginPlay();
	Handle->SetUpdatedPrimitive(AssemblyRoot);

	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (AMedXRPawn* XRPawn = Cast<AMedXRPawn>(Pawn)) // Core type only: stations may depend on Core
		{
			XRPawn->OnWristToggleChanged.AddDynamic(this, &AAnatomyAssemblyActor::HandleWristToggle);
		}
	}
	Rebuild();
}

void AAnatomyAssemblyActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}

void AAnatomyAssemblyActor::Clear()
{
	for (AAnatomyPartActor* P : PartActors)
	{
		if (IsValid(P))
		{
			P->Destroy();
		}
	}
	for (UStaticMeshComponent* G : Ghosts)
	{
		if (IsValid(G)) G->DestroyComponent();
	}
	for (UMedXRSnapTargetComponent* T : Targets)
	{
		if (IsValid(T)) T->DestroyComponent();
	}
	PartActors.Reset();
	Ghosts.Reset();
	Targets.Reset();
	Placed.Reset();
	PlacedCount = 0;
	Misses = 0;
	SumPosErr = SumRotErr = LastPosErr = LastRotErr = 0.f;
}

void AAnatomyAssemblyActor::Rebuild()
{
	Clear();

	if (!Definition)
	{
		UE_LOG(LogMedXRAnatomy, Warning, TEXT("%s has no assembly definition"), *GetName());
		StatusText->SetText(NSLOCTEXT("MedXR", "NoDef", "No anatomy set assigned"));
		return;
	}

	const UMedXRAnatomySettings* Settings = GetDefault<UMedXRAnatomySettings>();
	UMaterialInterface* GhostMat = Settings->GhostMaterial.LoadSynchronous();
	UMaterialInterface* PartMat = Settings->PartMaterial.LoadSynchronous();

	FRandomStream Rng(RandomSeed);
	UWorld* World = GetWorld();
	const FTransform RootWorld = AssemblyRoot->GetComponentTransform();

	for (int32 i = 0; i < Definition->Parts.Num(); ++i)
	{
		const FAnatomyPartDef& Def = Definition->Parts[i];
		if (!Def.Mesh)
		{
			continue; // the validator reports this in the editor
		}

		UMedXRSnapTargetComponent* Target = NewObject<UMedXRSnapTargetComponent>(this, *FString::Printf(TEXT("Target_%d"), i));
		Target->SetupAttachment(AssemblyRoot);
		Target->SetRelativeTransform(Def.TargetRelative);
		Target->PosToleranceMm = Def.PosToleranceMm;
		Target->RotToleranceDeg = Def.RotToleranceDeg;
		Target->RegisterComponent();
		Targets.Add(Target);

		UStaticMeshComponent* Ghost = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Ghost_%d"), i));
		Ghost->SetupAttachment(Target);
		Ghost->SetStaticMesh(Def.Mesh);
		Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ghost->SetCastShadow(false);
		if (GhostMat)
		{
			for (int32 m = 0; m < Ghost->GetNumMaterials(); ++m)
			{
				Ghost->SetMaterial(m, GhostMat);
			}
		}
		Ghost->SetVisibility(bShowGhosts);
		Ghost->RegisterComponent();
		Ghosts.Add(Ghost);

		// Scatter on the tray with a modest random yaw.
		const FVector2D Disc = FVector2D(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f)).GetSafeNormal() * Rng.FRandRange(0.2f, 1.f) * ScatterRadiusCm;
		const FVector TrayLocal = TrayOffset + FVector(Disc.X, Disc.Y, 4.0);
		const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(Rng.FRandRange(-Settings->ScatterMaxYawDeg, Settings->ScatterMaxYawDeg)));
		// Parts carry the target's scale so they match their ghost (snap commits at relative scale 1 under the target).
		const FTransform SpawnTM(Yaw * RootWorld.GetRotation() * Def.TargetRelative.GetRotation(), RootWorld.TransformPosition(TrayLocal),
			RootWorld.GetScale3D() * Def.TargetRelative.GetScale3D());

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AAnatomyPartActor* Part = World->SpawnActor<AAnatomyPartActor>(AAnatomyPartActor::StaticClass(), SpawnTM, Params);
		Part->Init(Def.Mesh, Def.Label, Target, i, PartMat);
		Part->GetGrabbable()->OnSnapEvaluated.AddDynamic(this, &AAnatomyAssemblyActor::HandlePartSnap);
		PartActors.Add(Part);
	}

	Placed.Init(false, Definition->Parts.Num());
	StartTime = World->GetTimeSeconds();

	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("AssemblyStart"), Definition->DisplayName.ToString(), NAME_None, (float)PartActors.Num());
	}
	UpdateStatus();
}

void AAnatomyAssemblyActor::HandlePartSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg)
{
	const AAnatomyPartActor* Part = Cast<AAnatomyPartActor>(Grabbable->GetOwner());
	if (!Part || !Placed.IsValidIndex(Part->GetPartIndex()))
	{
		return;
	}

	LastPosErr = PosErrMm;
	LastRotErr = RotErrDeg;

	if (!bSnapped)
	{
		++Misses;
		UpdateStatus();
		return;
	}

	const int32 Index = Part->GetPartIndex();
	if (!Placed[Index])
	{
		Placed[Index] = true;
		++PlacedCount;
		SumPosErr += PosErrMm;
		SumRotErr += RotErrDeg;
	}

	const int32 GhostIndex = Targets.IndexOfByKey(Grabbable->SnapTarget);
	if (Ghosts.IsValidIndex(GhostIndex))
	{
		Ghosts[GhostIndex]->SetVisibility(false); // hide each ghost once its part is snapped
	}

	UpdateStatus();

	if (PlacedCount == PartActors.Num() && PlacedCount > 0)
	{
		const float Seconds = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
		const float MeanPos = SumPosErr / PlacedCount;
		const float MeanRot = SumRotErr / PlacedCount;
		if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
		{
			Logger->LogEvent(TEXT("AssemblyComplete"), FString::Printf(TEXT("misses=%d time=%.1fs"), Misses, Seconds), NAME_None, MeanPos, MeanRot);
		}
		OnAssemblyCompleted.Broadcast(MeanPos, MeanRot, Seconds);
	}
}

void AAnatomyAssemblyActor::UpdateStatus()
{
	const int32 Total = PartActors.Num();
	FString S = FString::Printf(TEXT("Placed %d / %d   misses %d"), PlacedCount, Total, Misses);
	if (LastPosErr > 0.f || LastRotErr > 0.f)
	{
		S += FString::Printf(TEXT("\nlast: %.1f mm  %.1f deg"), LastPosErr, LastRotErr);
	}
	if (Total > 0 && PlacedCount == Total)
	{
		S += FString::Printf(TEXT("\nComplete - mean %.1f mm  %.1f deg"), SumPosErr / Total, SumRotErr / Total);
	}
	StatusText->SetText(FText::FromString(S));
}

void AAnatomyAssemblyActor::SetGhostsVisible(bool bVisible)
{
	bShowGhosts = bVisible;
	for (int32 i = 0; i < Ghosts.Num(); ++i)
	{
		const bool bPartPlaced = Targets.IsValidIndex(i) && Targets[i]->IsOccupied();
		Ghosts[i]->SetVisibility(bVisible && !bPartPlaced);
	}
}

void AAnatomyAssemblyActor::HandleWristToggle(bool bOn)
{
	SetGhostsVisible(bOn);
}
