#include "AnatomyAssemblyActor.h"

#include "AnatomyAssemblyDefinition.h"
#include "Audio/MedXRAudioSubsystem.h"
#include "AnatomyGuideViewModel.h"
#include "AnatomyGuideWidget.h"
#include "AnatomyPartActor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Interaction/MedXRGrabbableComponent.h"
#include "Interaction/MedXRPawn.h"
#include "Interaction/MedXRSnapTargetComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "MedXRAnatomy.h"
#include "MedXRAnatomySettings.h"
#include "Telemetry/MedXRSessionLogger.h"
#include "Training/MedXRTrainingSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "World/MedXRWorldPanel.h"

AAnatomyAssemblyActor::AAnatomyAssemblyActor()
{
	// Ticks only while a part is held, a part shows Wrong, or a hint is showing (see UpdateTickEnabled).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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
	Tray->SetRelativeLocation(AnatomyLayout::TrayCentre(TrayOffset)); // per instance in OnConstruction
	Tray->SetRelativeScale3D(FVector(0.4, 0.4, 0.02));
	Tray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tray->SetCastShadow(false);
	Tray->SetAbsolute(false, false, true); // tray does not grow when the model is scaled

	Handle = CreateDefaultSubobject<UMedXRGrabbableComponent>(TEXT("Handle"));
	Handle->bPullOnRayGrab = false; // ray-grabbing the base moves the whole model from where it is
	Handle->bAllowTwoHand = true;
	Handle->Priority = 0;

	GuideWidgetClass = UAnatomyGuideWidget::StaticClass();
}

void AAnatomyAssemblyActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// The constructor only sees the class default; a level instance's TrayOffset must move the tray mesh too.
	Tray->SetRelativeLocation(AnatomyLayout::TrayCentre(TrayOffset));
}

void AAnatomyAssemblyActor::BeginPlay()
{
	Super::BeginPlay();
	Handle->SetUpdatedPrimitive(AssemblyRoot);

	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (AMedXRPawn* XRPawn = Cast<AMedXRPawn>(Pawn)) // Core type only: stations may depend on Core
		{
			bShowGhosts = XRPawn->AreGuidesOn();
			XRPawn->OnWristToggleChanged.AddDynamic(this, &AAnatomyAssemblyActor::HandleWristToggle);
		}
	}

	// No subsystem (map played directly, tests): stay in Learn.
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		Mode = Training->GetMode();
		ModeChangedHandle = Training->OnModeChanged.AddUObject(this, &AAnatomyAssemblyActor::HandleModeChanged);
	}

	SpawnGuide(); // before the parts, so the guide sees every event from the first build on
	BuildParts(); // not Rebuild(): a level start must keep saved progress for Resume
	RestoreProgress();
}

void AAnatomyAssemblyActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		Training->OnModeChanged.Remove(ModeChangedHandle);
	}
	ModeChangedHandle.Reset();
	DestroyGuide();
	Clear();
	Super::EndPlay(EndPlayReason);
}

void AAnatomyAssemblyActor::HandleModeChanged(EMedXRTrainingMode NewMode)
{
	SetTrainingMode(NewMode); // re-applies ghost visibility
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
	Trackers.Reset();
	Placed.Reset();
	PlacedCount = 0;
	RestoredCount = 0;
	Misses = 0;
	SumPosErr = SumRotErr = 0.f;
	FirstGrabTime = -1.0;
	CompletedTime = -1.0;
	bCompleted = false;
	Hint.Cancel();
	bHintWasActive = false;
	SetActorTickEnabled(false);
}

void AAnatomyAssemblyActor::Rebuild()
{
	if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
	{
		Training->ClearCurrentModuleProgress(); // explicit restart: the saved parts no longer match the scene
	}
	BuildParts();
}

void AAnatomyAssemblyActor::BuildParts()
{
	Clear();

	if (!Definition)
	{
		UE_LOG(LogMedXRAnatomy, Warning, TEXT("%s has no assembly definition"), *GetName());
		OnAssemblyStateChanged.Broadcast();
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
		Target->PosToleranceMm = FMath::Max(Def.PosToleranceMm, MinSnapPosToleranceMm);
		Target->RotToleranceDeg = FMath::Max(Def.RotToleranceDeg, MinSnapRotToleranceDeg);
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
		Ghost->SetVisibility(false); // ApplyGhostVisibility below decides, by mode
		Ghost->RegisterComponent();
		Ghosts.Add(Ghost);

		// Scatter on the tray with a modest random yaw.
		const FVector2D Disc = FVector2D(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f)).GetSafeNormal() * Rng.FRandRange(0.2f, 1.f) * ScatterRadiusCm;
		// Long parts are turned to lie across the table (away from the assembly) and only wobble a little.
		const FBox MeshBox = Def.Mesh->GetBoundingBox();
		const FVector PartScale = Def.TargetRelative.GetScale3D();
		const FQuat TargetRot = Def.TargetRelative.GetRotation();
		const double AlignDeg = AnatomyLayout::TrayAlignYawDeg(MeshBox, TargetRot, PartScale);
		const FQuat Aligned = FQuat(FVector::UpVector, FMath::DegreesToRadians(AlignDeg)) * TargetRot;
		const double MaxYaw = AnatomyLayout::ScatterYawLimitDeg(AnatomyLayout::FootprintXY(MeshBox, Aligned, PartScale), Settings->ScatterMaxYawDeg);
		const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(Rng.FRandRange(-MaxYaw, MaxYaw)));
		const FQuat LocalRot = Yaw * Aligned;
		const FQuat WorldRot = RootWorld.GetRotation() * LocalRot;

		// Rest the part on the tray: its lowest point (rotated, scaled bounds in assembly-local cm) on the tray top.
		const FTransform PartLocal(LocalRot, FVector::ZeroVector, PartScale);
		const double PivotZ = AnatomyLayout::RestingPivotZ(MeshBox, PartLocal, AnatomyLayout::TrayTopZ(TrayOffset));
		const double FootY = AnatomyLayout::FootprintXY(MeshBox, LocalRot, PartScale).Y;
		const FVector TrayLocal(TrayOffset.X + Disc.X, TrayOffset.Y + AnatomyLayout::ClampScatterY(Disc.Y, FootY), PivotZ);

		// Parts carry the target's scale so they match their ghost (snap commits at relative scale 1 under the target).
		const FTransform SpawnTM(WorldRot, RootWorld.TransformPosition(TrayLocal), RootWorld.GetScale3D() * Def.TargetRelative.GetScale3D());

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AAnatomyPartActor* Part = World->SpawnActor<AAnatomyPartActor>(AAnatomyPartActor::StaticClass(), SpawnTM, Params);
		Part->Init(Def.Mesh, Def.Label, Target, i, PartMat);
		UMedXRGrabbableComponent* Grabbable = Part->GetGrabbable();
		Grabbable->OnSnapEvaluated.AddDynamic(this, &AAnatomyAssemblyActor::HandlePartSnap);
		Grabbable->OnGrabbed.AddDynamic(this, &AAnatomyAssemblyActor::HandlePartGrabbed);
		Grabbable->OnReleased.AddDynamic(this, &AAnatomyAssemblyActor::HandlePartReleased);
		PartActors.Add(Part);
		Trackers.AddDefaulted();
	}

	Placed.Init(false, Definition->Parts.Num());
	ApplyGhostVisibility();

	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("AssemblyStart"), Definition->DisplayName.ToString(),
			*StaticEnum<EMedXRTrainingMode>()->GetNameStringByValue((int64)Mode), (float)PartActors.Num());
	}
}

void AAnatomyAssemblyActor::RestoreProgress()
{
	UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this);
	if (!Training || !Training->IsResuming() || !Training->GetCurrentModule())
	{
		return;
	}

	const FMedXRModuleProgress Progress = Training->GetProgress(Training->GetCurrentModule());
	{
		TGuardValue<bool> Guard(bRestoring, true);
		for (const int32 PartIndex : Progress.PlacedParts)
		{
			if (AAnatomyPartActor* Part = GetPart(PartIndex))
			{
				Part->GetGrabbable()->SnapNow(); // -> HandlePartSnap, restore path
			}
		}
	}
	UE_LOG(LogMedXRAnatomy, Log, TEXT("%s resumed with %d of %d parts placed"), *GetName(), RestoredCount, PartActors.Num());
	ApplyGhostVisibility();
}

void AAnatomyAssemblyActor::HandlePartGrabbed(UMedXRGrabbableComponent* Grabbable, UMedXRInteractorComponent* Interactor)
{
	AAnatomyPartActor* Part = Cast<AAnatomyPartActor>(Grabbable->GetOwner());
	const int32 Slot = FindSlot(Part);
	if (Slot == INDEX_NONE)
	{
		return;
	}

	const double T = Now();
	if (FirstGrabTime < 0.0)
	{
		FirstGrabTime = T; // the clock starts when the learner starts, not when the level loads
	}

	const float Distance = SlotDistanceCm(Slot);
	const float NearRadius = GetDefault<UMedXRAnatomySettings>()->NearRadiusCm;
	SetSlotState(Slot, [&](AnatomySnap::FTracker& Tr)
	{
		Tr.Grab();
		Tr.Update(T, Distance, NearRadius);
	});

	OnPartGrabbed.Broadcast(Part, Part->GetPartIndex());
	UpdateTickEnabled();
}

void AAnatomyAssemblyActor::HandlePartReleased(UMedXRGrabbableComponent* Grabbable, UMedXRInteractorComponent* Interactor)
{
	AAnatomyPartActor* Part = Cast<AAnatomyPartActor>(Grabbable->GetOwner());
	const int32 Slot = FindSlot(Part);
	if (Slot == INDEX_NONE)
	{
		return;
	}

	OnPartReleased.Broadcast(Part, Part->GetPartIndex());

	// With a free target the grabbable evaluates the snap right after this event (HandlePartSnap sets the state).
	if (!Grabbable->SnapTarget || Grabbable->SnapTarget->IsOccupied())
	{
		const double T = Now();
		SetSlotState(Slot, [T](AnatomySnap::FTracker& Tr) { Tr.Release(false, false, T, 0.0); });
		UpdateTickEnabled();
	}
}

void AAnatomyAssemblyActor::HandlePartSnap(UMedXRGrabbableComponent* Grabbable, bool bSnapped, float PosErrMm, float RotErrDeg)
{
	AAnatomyPartActor* Part = Cast<AAnatomyPartActor>(Grabbable->GetOwner());
	const int32 Slot = FindSlot(Part);
	if (Slot == INDEX_NONE || !Placed.IsValidIndex(Part->GetPartIndex()))
	{
		return;
	}
	const int32 Index = Part->GetPartIndex();

	if (bRestoring)
	{
		if (bSnapped && !Placed[Index])
		{
			Placed[Index] = true;
			++PlacedCount;
			++RestoredCount;
			SetSlotState(Slot, [](AnatomySnap::FTracker& Tr) { Tr.ForcePlaced(); });
		}
		return;
	}

	const UMedXRAnatomySettings* Settings = GetDefault<UMedXRAnatomySettings>();
	const double T = Now();
	if (!bSnapped)
	{
		const bool bMiss = AnatomySnap::IsMiss(false, PosErrMm * 0.1f, Settings->NearRadiusCm);
		if (bMiss)
		{
			++Misses;
		}
		SetSlotState(Slot, [&](AnatomySnap::FTracker& Tr) { Tr.Release(false, bMiss, T, Settings->WrongSeconds); });
		UpdateTickEnabled();
		if (bMiss)
		{
			OnPartMissed.Broadcast(Part, Index, PosErrMm, RotErrDeg);
		}
		return;
	}

	if (!Placed[Index])
	{
		Placed[Index] = true;
		++PlacedCount;
		SumPosErr += PosErrMm;
		SumRotErr += RotErrDeg;
		if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
		{
			Training->RecordPlacedPart(Index); // saves immediately; no-op when no module is current
		}
	}

	SetSlotState(Slot, [T](AnatomySnap::FTracker& Tr) { Tr.Release(true, false, T, 0.0); });
	ApplyGhostVisibility(); // hide each ghost once its part is snapped
	UpdateTickEnabled();
	OnPartPlaced.Broadcast(Part, Index, PosErrMm, RotErrDeg);

	if (!bCompleted && PlacedCount == PartActors.Num() && PlacedCount > 0)
	{
		bCompleted = true;
		CompletedTime = T;
		const FAnatomyAssemblyResults Results = GetResults();
		if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
		{
			Logger->LogEvent(TEXT("AssemblyComplete"), FString::Printf(TEXT("misses=%d time=%.1fs"), Results.Misses, Results.ElapsedSeconds),
				*StaticEnum<EMedXRTrainingMode>()->GetNameStringByValue((int64)Mode), Results.MeanPosErrMm, Results.MeanRotErrDeg);
		}
		if (UMedXRTrainingSubsystem* Training = UMedXRTrainingSubsystem::Get(this))
		{
			Training->RecordCompleted();
		}
		UMedXRAudioSubsystem::Play(this, MedXRCue::SuccessFlourish);
		OnAssemblyCompleted.Broadcast(Results);
	}
}

void AAnatomyAssemblyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double T = Now();
	const float NearRadius = GetDefault<UMedXRAnatomySettings>()->NearRadiusCm;
	for (int32 Slot = 0; Slot < Trackers.Num(); ++Slot)
	{
		if (Trackers[Slot].NeedsUpdate())
		{
			const float Distance = SlotDistanceCm(Slot);
			SetSlotState(Slot, [&](AnatomySnap::FTracker& Tr) { Tr.Update(T, Distance, NearRadius); });
		}
	}

	if (Hint.IsActive(T) != bHintWasActive)
	{
		ApplyGhostVisibility(); // the Practice hint ran out
	}
	UpdateTickEnabled();
}

void AAnatomyAssemblyActor::SetSlotState(int32 Slot, TFunctionRef<void(AnatomySnap::FTracker&)> Change)
{
	AnatomySnap::FTracker& Tr = Trackers[Slot];
	const EAnatomySnapState Old = Tr.State;
	Change(Tr);
	if (Tr.State != Old)
	{
		AAnatomyPartActor* Part = PartActors[Slot];
		OnSnapStateChanged.Broadcast(Part, Part ? Part->GetPartIndex() : INDEX_NONE, Tr.State, Old);
	}
}

void AAnatomyAssemblyActor::UpdateTickEnabled()
{
	bool bNeeded = Hint.IsActive(Now());
	for (const AnatomySnap::FTracker& Tr : Trackers)
	{
		bNeeded |= Tr.NeedsUpdate();
	}
	if (IsActorTickEnabled() != bNeeded)
	{
		SetActorTickEnabled(bNeeded);
	}
}

void AAnatomyAssemblyActor::SpawnGuide()
{
	if (!bShowGuidePanel || !GuideWidgetClass)
	{
		return;
	}

	// The assembly owns the viewmodel; the panel only shows it.
	GuideViewModel = NewObject<UAnatomyGuideViewModel>(this);
	GuideViewModel->InitializeViewModel(this);

	const FTransform RootWorld = AssemblyRoot->GetComponentTransform();
	const FTransform PanelTM(RootWorld.GetRotation(), RootWorld.GetLocation() + RootWorld.GetRotation().RotateVector(GuidePanelOffset));
	GuidePanel = GetWorld()->SpawnActorDeferred<AMedXRWorldPanel>(AMedXRWorldPanel::StaticClass(), PanelTM, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!GuidePanel)
	{
		return;
	}
	GuidePanel->SetWidgetClass(GuideWidgetClass);
	GuidePanel->SetViewModel(GuideViewModel);
	GuidePanel->SetFacePlayer(true);
	GuidePanel->FinishSpawning(PanelTM);

	// Follows the assembly when it is moved, but keeps its size when the model is scaled.
	const FVector PanelScale = GuidePanel->GetRootComponent()->GetComponentScale(); // the panel component's 1 px = 1 mm scale
	GuidePanel->AttachToComponent(AssemblyRoot, FAttachmentTransformRules::KeepWorldTransform);
	GuidePanel->GetRootComponent()->SetAbsolute(false, false, true);
	GuidePanel->GetRootComponent()->SetWorldScale3D(PanelScale);
}

void AAnatomyAssemblyActor::DestroyGuide()
{
	if (GuideViewModel)
	{
		GuideViewModel->DeinitializeViewModel();
		GuideViewModel = nullptr;
	}
	if (IsValid(GuidePanel))
	{
		GuidePanel->Destroy();
	}
	GuidePanel = nullptr;
}

void AAnatomyAssemblyActor::ApplyGhostVisibility()
{
	bHintWasActive = IsHintActive();
	const bool bShow = AreGhostsShown();
	for (int32 i = 0; i < Ghosts.Num(); ++i)
	{
		const bool bPartPlaced = Trackers.IsValidIndex(i) && Trackers[i].State == EAnatomySnapState::Placed;
		Ghosts[i]->SetVisibility(bShow && !bPartPlaced);
	}
	OnAssemblyStateChanged.Broadcast();
}

void AAnatomyAssemblyActor::SetGhostsVisible(bool bVisible)
{
	bShowGhosts = bVisible;
	ApplyGhostVisibility();
}

void AAnatomyAssemblyActor::ShowHint()
{
	if (Mode != EMedXRTrainingMode::Practice)
	{
		return; // Learn already shows ghosts; Assess has no hints
	}
	Hint.Show(Now(), GetDefault<UMedXRAnatomySettings>()->HintSeconds);
	UMedXRAudioSubsystem::Play(this, MedXRCue::Hint);
	if (UMedXRSessionLogger* Logger = UMedXRSessionLogger::Get(this))
	{
		Logger->LogEvent(TEXT("AssemblyHint"), Definition ? Definition->DisplayName.ToString() : FString(), NAME_None, (float)PlacedCount);
	}
	ApplyGhostVisibility();
	UpdateTickEnabled();
}

void AAnatomyAssemblyActor::SetTrainingMode(EMedXRTrainingMode InMode)
{
	Mode = InMode;
	if (Mode != EMedXRTrainingMode::Practice)
	{
		Hint.Cancel();
	}
	ApplyGhostVisibility();
	UpdateTickEnabled();
}

void AAnatomyAssemblyActor::HandleWristToggle(bool bOn)
{
	SetGhostsVisible(bOn);
}

// ---- Queries ----

double AAnatomyAssemblyActor::Now() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

int32 AAnatomyAssemblyActor::FindSlot(const AAnatomyPartActor* Part) const
{
	if (!Part)
	{
		return INDEX_NONE;
	}
	return PartActors.IndexOfByPredicate([Part](const TObjectPtr<AAnatomyPartActor>& P) { return P.Get() == Part; });
}

AAnatomyPartActor* AAnatomyAssemblyActor::GetPart(int32 PartIndex) const
{
	for (AAnatomyPartActor* P : PartActors)
	{
		if (P && P->GetPartIndex() == PartIndex)
		{
			return P;
		}
	}
	return nullptr;
}

FText AAnatomyAssemblyActor::GetPartLabel(int32 PartIndex) const
{
	return Definition && Definition->Parts.IsValidIndex(PartIndex) ? Definition->Parts[PartIndex].Label : FText::GetEmpty();
}

float AAnatomyAssemblyActor::SlotDistanceCm(int32 Slot) const
{
	const AAnatomyPartActor* Part = PartActors.IsValidIndex(Slot) ? PartActors[Slot].Get() : nullptr;
	const UMedXRSnapTargetComponent* Target = Targets.IsValidIndex(Slot) ? Targets[Slot].Get() : nullptr;
	if (!Part || !Target || !Part->GetMeshComponent())
	{
		return -1.f;
	}
	return Target->Evaluate(Part->GetMeshComponent()->GetComponentTransform()).PosErrMm * 0.1f;
}

float AAnatomyAssemblyActor::GetPartDistanceToTarget(const AAnatomyPartActor* Part) const
{
	return SlotDistanceCm(FindSlot(Part));
}

float AAnatomyAssemblyActor::GetPartAngleToTarget(const AAnatomyPartActor* Part) const
{
	const int32 Slot = FindSlot(Part);
	if (Slot == INDEX_NONE || !Targets.IsValidIndex(Slot) || !Targets[Slot] || !Part->GetMeshComponent())
	{
		return -1.f;
	}
	return Targets[Slot]->Evaluate(Part->GetMeshComponent()->GetComponentTransform()).RotErrDeg;
}

EAnatomySnapState AAnatomyAssemblyActor::GetPartSnapState(const AAnatomyPartActor* Part) const
{
	const int32 Slot = FindSlot(Part);
	return Trackers.IsValidIndex(Slot) ? Trackers[Slot].State : EAnatomySnapState::Ghost;
}

float AAnatomyAssemblyActor::GetElapsedSeconds() const
{
	if (FirstGrabTime < 0.0)
	{
		return 0.f;
	}
	const double End = bCompleted ? CompletedTime : Now();
	return static_cast<float>(FMath::Max(0.0, End - FirstGrabTime));
}

FAnatomyAssemblyResults AAnatomyAssemblyActor::GetResults() const
{
	FAnatomyAssemblyResults R;
	R.ElapsedSeconds = GetElapsedSeconds();
	R.Misses = Misses;
	R.Mode = Mode;
	R.PartCount = PartActors.Num();
	R.RestoredCount = RestoredCount;
	const int32 Scored = PlacedCount - RestoredCount;
	if (Scored > 0)
	{
		R.MeanPosErrMm = SumPosErr / Scored;
		R.MeanRotErrDeg = SumRotErr / Scored;
	}
	return R;
}

bool AAnatomyAssemblyActor::AreGhostsShown() const
{
	return AnatomySnap::ShouldShowGhosts(Mode, bShowGhosts, IsHintActive());
}

bool AAnatomyAssemblyActor::IsHintActive() const
{
	return Hint.IsActive(Now());
}
