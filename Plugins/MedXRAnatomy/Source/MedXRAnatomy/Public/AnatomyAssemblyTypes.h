#pragma once

#include "CoreMinimal.h"
#include "Training/MedXRTrainingTypes.h"
#include "AnatomyAssemblyTypes.generated.h"

/**
 * What one part is doing, for feedback (ring colour, status word). Local to the anatomy module;
 * the UI maps it onto its own Snap viewmodel state.
 */
UENUM(BlueprintType)
enum class EAnatomySnapState : uint8
{
	/** Loose: on the tray or set down, not held. */
	Ghost,
	/** In a hand, further than the near radius from its target. */
	Held,
	/** In a hand, within the near radius of its target. */
	Near,
	/** Snapped to its target. */
	Placed,
	/** A placement attempt just failed; lasts WrongSeconds, then returns to Held or Ghost. */
	Wrong,
};

/** End-of-assembly results, for the results panel (UI step 8). */
USTRUCT(BlueprintType)
struct MEDXRANATOMY_API FAnatomyAssemblyResults
{
	GENERATED_BODY()

	/** From the first part grab to the last placement (see AAnatomyAssemblyActor::GetElapsedSeconds). */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy", meta = (Units = "s"))
	float ElapsedSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy")
	int32 Misses = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy")
	EMedXRTrainingMode Mode = EMedXRTrainingMode::Learn;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy")
	int32 PartCount = 0;

	/** Parts pre-placed from saved progress (Resume). They are not in the mean errors. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy")
	int32 RestoredCount = 0;

	/** Mean placement error over the parts placed by hand this session. */
	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy", meta = (Units = "mm"))
	float MeanPosErrMm = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "MedXR|Anatomy", meta = (Units = "deg"))
	float MeanRotErrDeg = 0.f;
};

/** Pure anatomy feedback rules. No UObject, no world: unit-tested in Tests/AnatomyAssemblyTests.cpp. */
namespace AnatomySnap
{
	/** Held parts within this distance (cm, assembly-local like the snap tolerances) of their target are Near. */
	inline bool IsNear(float DistanceCm, float NearRadiusCm) { return DistanceCm <= NearRadiusCm; }

	/**
	 * A failed release counts as a miss (Wrong, +1 miss) only when the part was let go within the near radius,
	 * i.e. a real placement attempt. Setting a part down elsewhere is not a miss.
	 */
	inline bool IsMiss(bool bSnapped, float DistanceCm, float NearRadiusCm) { return !bSnapped && IsNear(DistanceCm, NearRadiusCm); }

	/** Learn: ghosts follow the Guides toggle. Practice: only while a hint is showing. Assess: never. */
	inline bool ShouldShowGhosts(EMedXRTrainingMode Mode, bool bGuidesOn, bool bHintActive)
	{
		switch (Mode)
		{
		case EMedXRTrainingMode::Learn:    return bGuidesOn;
		case EMedXRTrainingMode::Practice: return bHintActive;
		case EMedXRTrainingMode::Assess:   return false;
		}
		return bGuidesOn;
	}

	/** Practice-mode hint: ghosts show until Now reaches ActiveUntil. */
	struct FHintTimer
	{
		double ActiveUntil = -1.0;

		void Show(double Now, double Seconds) { ActiveUntil = Now + Seconds; }
		void Cancel() { ActiveUntil = -1.0; }
		bool IsActive(double Now) const { return Now < ActiveUntil; }
	};

	/**
	 * Snap state of one part. Each call returns true when State changed.
	 * Wrong holds for its full duration even if the part is grabbed again; it then resolves to Held/Near or Ghost.
	 */
	struct FTracker
	{
		EAnatomySnapState State = EAnatomySnapState::Ghost;
		bool bHeld = false;
		double WrongUntil = 0.0;

		bool Grab()
		{
			bHeld = true;
			return State == EAnatomySnapState::Wrong ? false : Set(EAnatomySnapState::Held);
		}

		/** Called each tick while NeedsUpdate(). DistanceCm is the part-to-target distance. */
		bool Update(double Now, float DistanceCm, float NearRadiusCm)
		{
			const EAnatomySnapState Old = State;
			if (State == EAnatomySnapState::Wrong && Now >= WrongUntil)
			{
				State = bHeld ? EAnatomySnapState::Held : EAnatomySnapState::Ghost;
			}
			if (bHeld && (State == EAnatomySnapState::Held || State == EAnatomySnapState::Near))
			{
				State = IsNear(DistanceCm, NearRadiusCm) ? EAnatomySnapState::Near : EAnatomySnapState::Held;
			}
			return State != Old;
		}

		/** Release with the snap outcome. bMissed comes from IsMiss(). */
		bool Release(bool bSnapped, bool bMissed, double Now, double WrongSeconds)
		{
			bHeld = false;
			if (bSnapped)
			{
				return Set(EAnatomySnapState::Placed);
			}
			if (bMissed)
			{
				WrongUntil = Now + WrongSeconds;
				return Set(EAnatomySnapState::Wrong);
			}
			return State == EAnatomySnapState::Wrong ? false : Set(EAnatomySnapState::Ghost);
		}

		/** Pre-placed from saved progress. */
		bool ForcePlaced()
		{
			bHeld = false;
			return Set(EAnatomySnapState::Placed);
		}

		bool NeedsUpdate() const { return bHeld || State == EAnatomySnapState::Wrong; }

	private:
		bool Set(EAnatomySnapState S)
		{
			const bool bChanged = State != S;
			State = S;
			return bChanged;
		}
	};
}

/** Tray layout. Pure math, unit-tested. All values are assembly-local cm. */
namespace AnatomyLayout
{
	/** The tray is the engine cube (100 cm) scaled to 2 cm thick, centred TrayDropCm below TrayOffset. */
	constexpr double TrayThicknessCm = 2.0;
	constexpr double TrayDropCm = 1.5;

	inline FVector TrayCentre(const FVector& TrayOffset) { return TrayOffset - FVector(0.0, 0.0, TrayDropCm); }

	inline double TrayTopZ(const FVector& TrayOffset) { return TrayCentre(TrayOffset).Z + 0.5 * TrayThicknessCm; }

	/**
	 * Pivot height at which a mesh with local bounds MeshBox, rotated and scaled by PartLocal (translation ignored),
	 * rests with its lowest point on a surface at SurfaceZ. Uses the transformed box, so a rotated part may sit a
	 * little high but never sinks in.
	 */
	inline double RestingPivotZ(const FBox& MeshBox, const FTransform& PartLocal, double SurfaceZ)
	{
		if (!MeshBox.IsValid)
		{
			return SurfaceZ;
		}
		const FBox Placed = MeshBox.TransformBy(FTransform(PartLocal.GetRotation(), FVector::ZeroVector, PartLocal.GetScale3D()));
		return SurfaceZ - Placed.Min.Z;
	}

	/** The tray is the engine cube (100 cm) scaled 0.4: 40 x 40 cm. */
	constexpr double TrayHalfSizeCm = 20.0;

	/** Footprint (X, Y size) of a mesh under a rotation and scale, assembly-local cm. */
	inline FVector2D FootprintXY(const FBox& MeshBox, const FQuat& LocalRot, const FVector& Scale)
	{
		if (!MeshBox.IsValid)
		{
			return FVector2D::ZeroVector;
		}
		const FVector Size = MeshBox.TransformBy(FTransform(LocalRot, FVector::ZeroVector, Scale)).GetSize();
		return FVector2D(Size.X, Size.Y);
	}

	/**
	 * Extra yaw (0 or 90 deg) so a loose part lies across the table (local X) rather than along it (local Y), where
	 * the assembled skeleton runs. Keeps long bones (femur, spine) from reaching off the tray into the assembly.
	 */
	inline double TrayAlignYawDeg(const FBox& MeshBox, const FQuat& LocalRot, const FVector& Scale)
	{
		const double AsIs = FootprintXY(MeshBox, LocalRot, Scale).Y;
		const double Turned = FootprintXY(MeshBox, FQuat(FVector::UpVector, UE_HALF_PI) * LocalRot, Scale).Y;
		return Turned < AsIs - UE_KINDA_SMALL_NUMBER ? 90.0 : 0.0;
	}

	/** Random scatter yaw limit: parts longer than the tray get only a small wobble, so they stay aligned. */
	inline double ScatterYawLimitDeg(const FVector2D& Footprint, double MaxYawDeg)
	{
		return Footprint.GetMax() > 2.0 * TrayHalfSizeCm ? FMath::Min(MaxYawDeg, 8.0) : MaxYawDeg;
	}

	/** Clamp a scatter offset along Y so the part stays within the tray's width where it can. */
	inline double ClampScatterY(double OffsetY, double FootprintY)
	{
		const double Room = FMath::Max(0.0, TrayHalfSizeCm - 0.5 * FootprintY);
		return FMath::Clamp(OffsetY, -Room, Room);
	}
}
