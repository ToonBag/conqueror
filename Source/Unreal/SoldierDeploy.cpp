// Pre-deployment rules for soldiers (GDD §10.7): locked in their DZ, no fighting.

#include "Soldier.h"

#include "DeploymentZone.h"
#include "GridManager.h"
#include "SquadPlayerController.h"
#include "GameFramework/PlayerState.h"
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

// ------------------------------------------------------------------------------------------------ Queued moves out of the DZ

ASquadPlayerController* ASoldier::GetDeployMoveHolder() const
{
	ASquadPlayerController* PC = nullptr;
	if (HasAuthority())
	{
		const APlayerState* Player = GetOwningPlayer();
		PC = Player ? Cast<ASquadPlayerController>(Player->GetOwner()) : nullptr;
	}
	else if (const UWorld* World = GetWorld())
	{
		PC = Cast<ASquadPlayerController>(World->GetFirstPlayerController());
	}
	return PC && PC->IsOwnSquad(this) ? PC : nullptr;
}

bool ASoldier::GetPendingDeployMove(FIntPoint& OutCell) const
{
	const ASquadPlayerController* PC = GetDeployMoveHolder();
	const FDeployMove* Move = PC ? PC->FindDeployMove(this) : nullptr;
	if (Move)
	{
		OutCell = Move->Cell;
	}
	return Move != nullptr;
}

bool ASoldier::QueueDeployMove(FIntPoint Goal, const TMap<const ASoldier*, FIntPoint>& GroupPlan)
{
	check(HasAuthority());
	ASquadPlayerController* PC = GetDeployMoveHolder();
	if (!PC || !Grid)
	{
		ShowMessage(TEXT("DZ LOCKED")); // Bot squads have no one to queue for; they wait in the DZ (GDD §10.7).
		return false;
	}
	// Cohesion (GDD §4.3) against where the mates will be heading at the start: their own queued moves, or the
	// cells this group order sends them to.
	TMap<const ASoldier*, FIntPoint> Plan;
	for (const FDeployMove& Move : PC->GetDeployMoves())
	{
		if (Move.Soldier && Move.Soldier != this)
		{
			Plan.Add(Move.Soldier, Move.Cell);
		}
	}
	Plan.Append(GroupPlan);
	const FIntPoint From = bStepping ? StepCell : CurrentCell;
	TArray<FIntPoint> NewPath;
	if (!IsCohesiveDestination(Goal, &Plan))
	{
		FIntPoint Clamped;
		if (!FindCohesiveDestination(Goal, &Plan, Clamped, NewPath) || IsCellAllowedNow(Clamped))
		{
			ShowMessage(TEXT("SQUAD LIMIT"));
			return false; // Nothing outside the DZ is near enough to the squad.
		}
		ShowMessage(TEXT("SQUAD LIMIT"));
		Goal = Clamped;
	}
	else if (!Grid->FindPath(From, Goal, this, NewPath))
	{
		ShowMessage(TEXT("NO PATH"));
		return false;
	}
	// The newest order wins: a walk inside the DZ in progress stops; the soldier sets off from here at the start.
	if (IsMoving())
	{
		StopAfterCurrentStep();
	}
	PC->SetDeployMove(this, Goal, MoveTemp(NewPath));
	ShowMessage(TEXT("MOVES AT START"), 2.5f);
	return true;
}
