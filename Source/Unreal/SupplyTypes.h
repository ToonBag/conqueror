#pragma once

#include "CoreMinimal.h"
#include "SquadTypes.h"
#include "SupplyTypes.generated.h"

class ASoldier;
class UWeaponData;

/** A kind of item in a team's pre-deployment supply pool (GDD §10.7). */
UENUM(BlueprintType)
enum class ESupplyItem : uint8
{
	/** The faction's machine gun with its standard ammo; replaces the rifle. */
	MachineGun,
	/** The faction's submachine gun with its standard ammo; replaces the rifle. */
	SubmachineGun,
	/** Extra rounds for whatever gun the soldier holds when the phase ends. */
	AmmoPack,
	Grenade,
	Medkit,
	C4
};

namespace SquadSupply
{
	constexpr int32 NumItems = 6;

	inline bool IsWeapon(ESupplyItem Item) { return Item == ESupplyItem::MachineGun || Item == ESupplyItem::SubmachineGun; }

	/** Display name, faction-specific for guns ("MG 42", "Thompson"). */
	UNREAL_API FString ItemName(ESupplyItem Item, ESquadTeam Team);

	/** Short tag for compact lists ("MG", "SMG", "AMMO", ...). */
	UNREAL_API const TCHAR* ItemTag(ESupplyItem Item);
}

/** How much of one item each squad brings to its team's pool (GDD §10.7). Set per map on AGridManager. */
USTRUCT(BlueprintType)
struct FSupplyRate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply")
	ESupplyItem Item = ESupplyItem::AmmoPack;

	/** Amount per squad on the team; the team's total is rounded down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (ClampMin = "0"))
	float PerSquad = 1.f;
};

/** What the CO / XO gave one squad and nobody has fitted yet (its stash). */
USTRUCT(BlueprintType)
struct FSquadSupply
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	int32 SquadId = 0;

	/** Indexed by ESupplyItem. */
	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	TArray<int32> Stash;

	/** Commanding player's name, or empty for a bot squad (for the SUPPLY list). */
	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	FString Commander;
};

/** Items a player has fitted to one of their soldiers during pre-deployment. */
USTRUCT(BlueprintType)
struct FSupplyFit
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	TObjectPtr<ASoldier> Soldier;

	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	ESupplyItem Item = ESupplyItem::AmmoPack;

	UPROPERTY(BlueprintReadOnly, Category = "Supply")
	int32 Count = 0;

	/** A fitted gun: the rifle it put away, given back if the gun is taken off. */
	UPROPERTY()
	TObjectPtr<UWeaponData> PutAway;
};
