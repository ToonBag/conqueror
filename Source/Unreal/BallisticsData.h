#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BallisticsData.generated.h"

/**
 * Tuning for the projectile combat model (GDD §16, squad.Ballistics 1). Every rifle round is a
 * server-simulated projectile that leaves the muzzle with a random angular error (spread) and stops on the
 * ground, on cover or on a soldier's hit shapes. Cover protects by physically hiding body parts.
 *
 * Starting values only: they are meant to be tuned from AI test matches (GDD §11.2).
 */
UCLASS(BlueprintType)
class UNREAL_API UBallisticsData : public UDataAsset
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------ Flight

	/** Muzzle velocity (cm/s). 85,000 = 850 m/s (M1 Garand / Gewehr 43). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1000", Units = "cm/s"))
	float MuzzleVelocity = 85000.f;

	/** A round that has hit nothing after this distance is dropped (beyond the 40 m firing range). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "100", Units = "cm"))
	float MaxRoundTravel = 6000.f;

	/** Chance (0-1) that a round passes through a hay bale cell instead of stopping in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", ClampMax = "1"))
	float HayPassThroughChance = 0.5f;

	/** Radius of a tree trunk (cm); rounds above the canopy block height pass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1", Units = "cm"))
	float TreeTrunkRadius = 22.f;

	// ------------------------------------------------------------------ Spread
	// One-sigma angular error = weapon SpreadMrad x posture x stress x injury (x target in cover, + aim error), plus recoil.

	/**
	 * Braced: resting the rifle on low cover (hay, low wall, window sill). 1 since GDD v0.83: the rest steadies the rifle
	 * but the soldier keeps its head down behind the cover, so it shoots no better than standing (was 0.6).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0.1"))
	float BracedSpreadMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0.1"))
	float CrouchedSpreadMultiplier = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0.1"))
	float ProneSpreadMultiplier = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0.1"))
	float InjuredSpreadMultiplier = 1.5f;

	/**
	 * Target in cover against the shooter (GDD §9.2 grid cover: hay, low wall, window, wall edge, tree): spread is
	 * multiplied by this, as only a small, moving piece of the target shows. Half the effect when its back is to the
	 * cover. 1 = cover only hides the body.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "1"))
	float CoveredTargetSpreadMultiplier = 1.f;

	/**
	 * Target in cover against the shooter: a one-sigma aim error of this size at the target (cm), added to the spread
	 * in quadrature. Unlike the angular spread it doesn't shrink at close range, so cover protects at every range
	 * (GDD §16.3). Half when its back is to the cover.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", Units = "cm"))
	float CoveredTargetAimErrorCm = 40.f;

	/**
	 * Stress widens spread by (1 / tier AccuracyMultiplier) ^ this. With the GDD §8.1 tiers (1.0 / 0.95 / 0.75 / 0.5)
	 * and exponent 1 that is x1.0 / x1.05 / x1.33 / x2.0.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0"))
	float StressSpreadExponent = 1.f;

	/** Recoil added per round fired (mrad). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0"))
	float RecoilPerShotMrad = 2.f;

	/** Recoil recovered per second (mrad/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0"))
	float RecoilRecoveryMradPerSecond = 8.f;

	/** Recoil never builds above this (mrad). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0"))
	float MaxRecoilMrad = 10.f;

	/** Samples used to estimate the hit chance shown in the HUD and used by target selection and bots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "4", ClampMax = "128"))
	int32 EstimateSamples = 64;

	// ------------------------------------------------------------------ Posture (cm)

	/** Braced: head centre this far above the top of the cover rested on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float BracedHeadAboveCover = 18.f;

	/** Braced: muzzle this far above the top of the cover rested on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float BracedMuzzleAboveCover = 12.f;

	/** Braced: the body leans this far towards the cover from the cell centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float BracedLeanForward = 25.f;

	/**
	 * Leaning on cover (GDD §9.2, §16.2): the whole body stands this far from its cell centre towards the cover, so it
	 * is up against it, when the cover is beside it (side-on) or it rests on / leans out past it. Model and hit
	 * spheres both move.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float CoverHugSideways = 45.f;

	/** As CoverHugSideways when facing a full-height cover square on (less, so the rifle doesn't go into it); blended by angle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float CoverHugFacing = 15.f;

	/**
	 * Allies sharing a cell (GDD §10.2) stand this far apart inside it, side by side along their cover when leaning on
	 * it, else round the cell centre (spread kept within 80 cm). Model, click shape and hit spheres all move.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float StackedBodySpacing = 45.f;

	/** Braced and reloading: the whole body drops this far, below the top of the cover. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float DuckDrop = 45.f;

	/** Leaning out past a wall edge: how far the head moves sideways past the soldier's cell centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Units = "cm"))
	float PeekSideways = 62.f;

	// ------------------------------------------------------------------ Stress (GDD §8.2 reinterpreted)

	/** A round passing within this distance (cm) of a soldier's chest stresses it, like an incoming shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0", Units = "cm"))
	float NearMissRadius = 150.f;

	/**
	 * Stress each passing round adds, before cover (GDD §16.5, provisional). Replaces USoldierData::StressPerIncomingShot
	 * in this model: one round can stress several soldiers, and a burst stresses for each round that passes close.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0"))
	float NearMissStress = 8.f;

	// ------------------------------------------------------------------ Friendly fire

	/** A round hitting a friendly soldier injures it (never kills). False: friendly rounds pass through. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Friendly Fire")
	bool bFriendlyFireInjures = true;
};
