#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoldierGhost.generated.h"

class ASoldier;
class UMaterialInterface;
class UPrimitiveComponent;

/**
 * GDD §9.3: what a player is left with when their team loses sight of an enemy soldier. A local, cosmetic,
 * never-replicated copy of the soldier's model frozen at the last pose and position this client saw, drawn in
 * a dithered, desaturated ghost material. It holds for USoldierVisualData::EnemyGhostHoldTime, fades out over
 * EnemyGhostFadeTime and destroys itself. It never moves: it only ever shows where the enemy was last seen.
 * Spawned by ASoldier::UpdateLocalVisibility on clients; it has no collision, so it can't be hovered or targeted.
 */
UCLASS(NotBlueprintable, Transient)
class UNREAL_API ASoldierGhost : public AActor
{
	GENERATED_BODY()

public:
	ASoldierGhost();

	/** Copies Source's visible model, rifle and grenade (or its bean parts) as they are this frame. False if nothing was visible. */
	bool CopyFrom(const ASoldier& Source, UMaterialInterface* Material, const FLinearColor& Color, float Opacity, float HoldTime, float FadeTime);

	/** Seconds since the ghost appeared (for tests and logs). */
	UFUNCTION(BlueprintPure, Category = "Ghost")
	float GetAge() const { return Age; }
	/** Current opacity, 0..Opacity. */
	UFUNCTION(BlueprintPure, Category = "Ghost")
	float GetCurrentOpacity() const { return CurrentOpacity; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void SetOpacity(float Value);
	void AddPiece(UPrimitiveComponent* Piece);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> Pieces;

	float Age = 0.f;
	float Hold = 1.f;
	float Fade = 0.5f;
	float StartOpacity = 0.6f;
	float CurrentOpacity = 0.f;
};
