// Pre-deployment rules for soldiers (GDD §10.7): locked in their DZ, no fighting.

#include "Soldier.h"

#include "DeploymentZone.h"
#include "SquadGameState.h"
#include "LootSystem.h"
#include "WeaponData.h"

bool ASoldier::IsDeploymentLocked() const
{
	return ASquadGameState::IsDeploymentPhase(this);
}

bool ASoldier::IsCellAllowedNow(FIntPoint Cell) const
{
	if (!IsDeploymentLocked())
	{
		return true;
	}
	const ADeploymentZone* Zone = ADeploymentZone::FindForTeam(this, Team);
	return !Zone || Zone->ContainsCell(Cell); // A map without a DZ doesn't lock anyone in.
}

FString ASoldier::GetKitSummary() const
{
	const UWeaponData* Gun = Inventory.Weapons.Num() > 0 ? Inventory.Weapons[0].Weapon.Get() : nullptr;
	return FString::Printf(TEXT("%s %d+%d gren %d med %d c4 %d"), *SquadLoot::WeaponName(Gun),
		Inventory.Weapons.Num() > 0 ? Inventory.Weapons[0].LoadedRounds : 0, Gun ? Inventory.GetAmmo(Gun) : 0,
		Inventory.Grenades, Inventory.Medkits, GetBuildableCount(EBuildableKind::C4));
}

void ASoldier::AddBuildable(EBuildableKind Kind, int32 Count)
{
	if (HasAuthority() && Count > 0)
	{
		BuildableCounts.FindOrAdd(Kind) += Count;
	}
}
