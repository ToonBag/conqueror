// The team supply pool of pre-deployment (GDD §10.7): the CO / XO hand items to squads, players fit them to
// their soldiers, and when the phase ends everything is applied and the leftovers go into the DZ's supply crate.

#include "TacticalPlan.h"

#include "DeploymentZone.h"
#include "GridManager.h"
#include "LootPile.h"
#include "Soldier.h"
#include "SquadGameMode.h"
#include "SquadPlayerController.h"
#include "SquadPlayerState.h"
#include "WeaponData.h"
#include "EngineUtils.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadSupply, Log, All);

namespace
{
	int32 ItemIndex(ESupplyItem Item) { return static_cast<int32>(Item); }

	/** Living soldiers of one squad, by squad number. */
	TArray<ASoldier*> SquadSoldiers(UWorld* World, ESquadTeam Team, int32 SquadId)
	{
		TArray<ASoldier*> Out;
		for (TActorIterator<ASoldier> It(World); It; ++It)
		{
			if (It->Team == Team && It->SquadId == SquadId && !It->IsDead())
			{
				Out.Add(*It);
			}
		}
		Out.Sort([](const ASoldier& A, const ASoldier& B) { return A.GetSquadNumber() < B.GetSquadNumber(); });
		return Out;
	}

	FString RoleTag(const ASquadPlayerState* PS)
	{
		if (!PS)
		{
			return TEXT("");
		}
		return PS->TacticalRole == ETacticalRole::CO ? TEXT("CO") : PS->TacticalRole == ETacticalRole::XO ? TEXT("XO") : PS->GetRankAbbreviation();
	}
}

FString SquadSupply::ItemName(ESupplyItem Item, ESquadTeam Team)
{
	const bool bAllies = Team == ESquadTeam::Allies;
	switch (Item)
	{
	case ESupplyItem::MachineGun:    return bAllies ? TEXT("M1919") : TEXT("MG 42");
	case ESupplyItem::SubmachineGun: return bAllies ? TEXT("Thompson") : TEXT("MP 40");
	case ESupplyItem::AmmoPack:      return TEXT("Ammo pack");
	case ESupplyItem::Grenade:       return TEXT("Grenade");
	case ESupplyItem::Medkit:        return TEXT("Medkit");
	default:                         return TEXT("C4");
	}
}

const TCHAR* SquadSupply::ItemTag(ESupplyItem Item)
{
	switch (Item)
	{
	case ESupplyItem::MachineGun:    return TEXT("MG");
	case ESupplyItem::SubmachineGun: return TEXT("SMG");
	case ESupplyItem::AmmoPack:      return TEXT("AMMO");
	case ESupplyItem::Grenade:       return TEXT("GREN");
	case ESupplyItem::Medkit:        return TEXT("MED");
	default:                         return TEXT("C4");
	}
}

// ==================================================================== Queries

const FSquadSupply* ATacticalPlan::FindSquadSupply(int32 SquadId) const
{
	return SquadSupplies.FindByPredicate([SquadId](const FSquadSupply& S) { return S.SquadId == SquadId; });
}

FSquadSupply* ATacticalPlan::FindSquadSupplyMutable(int32 SquadId)
{
	return SquadSupplies.FindByPredicate([SquadId](const FSquadSupply& S) { return S.SquadId == SquadId; });
}

int32 ATacticalPlan::GetStashCount(int32 SquadId, ESupplyItem Item) const
{
	const FSquadSupply* S = FindSquadSupply(SquadId);
	return S && S->Stash.IsValidIndex(ItemIndex(Item)) ? S->Stash[ItemIndex(Item)] : 0;
}

FSupplyFit* ATacticalPlan::FindFit(const ASoldier* Soldier, ESupplyItem Item)
{
	return SupplyFits.FindByPredicate([Soldier, Item](const FSupplyFit& F) { return F.Soldier == Soldier && F.Item == Item; });
}

int32 ATacticalPlan::GetFittedCount(const ASoldier* Soldier, ESupplyItem Item) const
{
	const FSupplyFit* Fit = SupplyFits.FindByPredicate([Soldier, Item](const FSupplyFit& F) { return F.Soldier == Soldier && F.Item == Item; });
	return Fit ? Fit->Count : 0;
}

// ==================================================================== Server

void ATacticalPlan::OpenSupply(const TArray<int32>& Pool, const TArray<int32>& SquadIds, UWeaponData* InTeamRifle)
{
	if (!HasAuthority())
	{
		return;
	}
	SupplyPool = Pool;
	SupplyPool.SetNumZeroed(SquadSupply::NumItems);
	SquadSupplies.Reset();
	for (const int32 Id : SquadIds)
	{
		FSquadSupply& S = SquadSupplies.AddDefaulted_GetRef();
		S.SquadId = Id;
		S.Stash.SetNumZeroed(SquadSupply::NumItems);
	}
	SupplyFits.Reset();
	TeamRifle = InTeamRifle;
	bSupplyOpen = true;
	ForceNetUpdate();
	UE_LOG(LogSquadSupply, Log, TEXT("%s supply pool: %d MG, %d SMG, %d ammo packs, %d grenades, %d medkits, %d C4 for %d squads."),
		Team == ESquadTeam::Allies ? TEXT("Allied") : TEXT("Axis"), SupplyPool[0], SupplyPool[1], SupplyPool[2], SupplyPool[3],
		SupplyPool[4], SupplyPool[5], SquadIds.Num());
}

void ATacticalPlan::SetSquadCommander(int32 SquadId, const FString& Name)
{
	if (FSquadSupply* S = FindSquadSupplyMutable(SquadId); S && S->Commander != Name)
	{
		S->Commander = Name;
		ForceNetUpdate();
	}
}

void ATacticalPlan::NotifyTeam(int32 SquadId, const FString& Text, bool bCommandOnly) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ASquadPlayerController* PC = Cast<ASquadPlayerController>(It->Get());
		const ASquadPlayerState* PS = PC ? PC->GetSquadPlayerState() : nullptr;
		if (!PS || PC->PlayerTeam != Team)
		{
			continue;
		}
		if ((SquadId == INDEX_NONE || PC->PlayerSquadId == SquadId) && (!bCommandOnly || PS->HasCommandRole()))
		{
			PC->ClientSupplyNotice(Text);
		}
	}
}

bool ATacticalPlan::AssignSupply(ASquadPlayerState* By, ESupplyItem Item, int32 SquadId, int32 Delta)
{
	FSquadSupply* Squad = FindSquadSupplyMutable(SquadId);
	if (!HasAuthority() || !bSupplyOpen || !IsOnTeam(By) || !By->HasCommandRole() || !Squad || (Delta != 1 && Delta != -1))
	{
		return false;
	}
	const int32 I = ItemIndex(Item);
	if (!SupplyPool.IsValidIndex(I) || (Delta > 0 && SupplyPool[I] <= 0) || (Delta < 0 && Squad->Stash[I] <= 0))
	{
		return false;
	}
	SupplyPool[I] -= Delta;
	Squad->Stash[I] += Delta;
	ForceNetUpdate();
	const FString Name = SquadSupply::ItemName(Item, Team);
	if (Delta > 0)
	{
		NotifyTeam(SquadId, FString::Printf(TEXT("%s %s gave your squad 1 x %s"), *RoleTag(By), *By->GetPlayerName(), *Name));
	}
	return true;
}

bool ATacticalPlan::FitSupply(ASquadPlayerState* By, int32 BySquadId, ASoldier* Soldier, ESupplyItem Item, int32 Delta)
{
	if (!HasAuthority() || !bSupplyOpen || !IsOnTeam(By) || !Soldier || Soldier->IsDead() || Soldier->Team != Team
		|| Soldier->SquadId != BySquadId || (Delta != 1 && Delta != -1))
	{
		return false;
	}
	FSquadSupply* Squad = FindSquadSupplyMutable(BySquadId);
	const int32 I = ItemIndex(Item);
	if (!Squad || !Squad->Stash.IsValidIndex(I))
	{
		return false;
	}
	FSupplyFit* Fit = FindFit(Soldier, Item);
	if (Delta > 0)
	{
		if (Squad->Stash[I] <= 0)
		{
			return false;
		}
		if (SquadSupply::IsWeapon(Item))
		{
			// One gun per soldier (GDD §5.5): the fitted gun replaces the rifle, which is put away.
			if (GetFittedCount(Soldier, ESupplyItem::MachineGun) + GetFittedCount(Soldier, ESupplyItem::SubmachineGun) > 0)
			{
				Soldier->ShowMessage(TEXT("HAS A GUN"));
				return false;
			}
			const ASquadGameMode* GM = GetWorld()->GetAuthGameMode<ASquadGameMode>();
			UWeaponData* Gun = GM ? GM->GetSupplyWeapon(Item, Team) : nullptr;
			if (!Gun)
			{
				return false;
			}
			UWeaponData* Rifle = Soldier->GetInventory().Weapons.Num() > 0 ? Soldier->GetInventory().Weapons[0].Weapon.Get() : nullptr;
			Soldier->EquipStartingWeapon(Gun);
			Fit = &SupplyFits.AddDefaulted_GetRef();
			Fit->Soldier = Soldier;
			Fit->Item = Item;
			Fit->PutAway = Rifle;
		}
		else if (!Fit)
		{
			Fit = &SupplyFits.AddDefaulted_GetRef();
			Fit->Soldier = Soldier;
			Fit->Item = Item;
		}
		Fit->Count += 1;
		Squad->Stash[I] -= 1;
	}
	else
	{
		if (!Fit || Fit->Count <= 0)
		{
			return false;
		}
		if (SquadSupply::IsWeapon(Item) && Fit->PutAway)
		{
			Soldier->EquipStartingWeapon(Fit->PutAway); // The rifle comes back with its standard ammo.
		}
		Fit->Count -= 1;
		Squad->Stash[I] += 1;
		if (Fit->Count <= 0)
		{
			SupplyFits.RemoveAll([Soldier, Item](const FSupplyFit& F) { return F.Soldier == Soldier && F.Item == Item; });
		}
	}
	ForceNetUpdate();
	return true;
}

bool ATacticalPlan::ReturnSupply(ASquadPlayerState* By, int32 BySquadId, ESupplyItem Item)
{
	FSquadSupply* Squad = FindSquadSupplyMutable(BySquadId);
	const int32 I = ItemIndex(Item);
	if (!HasAuthority() || !bSupplyOpen || !IsOnTeam(By) || !Squad || !Squad->Stash.IsValidIndex(I) || Squad->Stash[I] <= 0)
	{
		return false;
	}
	Squad->Stash[I] -= 1;
	SupplyPool[I] += 1;
	ForceNetUpdate();
	NotifyTeam(INDEX_NONE, FString::Printf(TEXT("%s %s returned 1 x %s"), *RoleTag(By), *By->GetPlayerName(),
		*SquadSupply::ItemName(Item, Team)), true);
	return true;
}

void ATacticalPlan::ShareOutEvenly()
{
	if (!HasAuthority() || SquadSupplies.IsEmpty())
	{
		return;
	}
	for (int32 I = 0; I < SupplyPool.Num(); ++I)
	{
		for (int32 N = 0; SupplyPool[I] > 0; ++N)
		{
			SquadSupplies[N % SquadSupplies.Num()].Stash[I] += 1;
			SupplyPool[I] -= 1;
		}
	}
	ForceNetUpdate();
}

void ATacticalPlan::ApplyItem(ASoldier& Soldier, ESupplyItem Item, int32 Count)
{
	if (Count <= 0)
	{
		return;
	}
	FLootInventory& Inv = Soldier.GetLootInventory();
	switch (Item)
	{
	case ESupplyItem::AmmoPack:
		if (Inv.Weapons.Num() > 0 && Inv.Weapons[0].Weapon)
		{
			UWeaponData* Gun = Inv.Weapons[0].Weapon;
			Inv.AddAmmo(Gun, Gun->GetAmmoPackRounds() * Count);
		}
		break;
	case ESupplyItem::Grenade: Inv.Grenades += Count; break;
	case ESupplyItem::Medkit:  Inv.Medkits += Count; break;
	case ESupplyItem::C4:      Soldier.AddBuildable(EBuildableKind::C4, Count); break;
	default: break; // Guns are fitted as they are handed out.
	}
}

void ATacticalPlan::CloseSupply()
{
	if (!HasAuthority() || !bSupplyOpen)
	{
		return;
	}
	bSupplyOpen = false;
	UWorld* World = GetWorld();
	const ASquadGameMode* GM = World->GetAuthGameMode<ASquadGameMode>();

	// ---- What players fitted (guns are already in hand).
	for (const FSupplyFit& Fit : SupplyFits)
	{
		if (ASoldier* Soldier = Fit.Soldier.Get(); Soldier && !Soldier->IsDead() && !SquadSupply::IsWeapon(Fit.Item))
		{
			ApplyItem(*Soldier, Fit.Item, Fit.Count);
		}
	}

	// ---- Stashes nobody fitted: guns to riflemen (soldier 1 last), the rest shared out lowest number first.
	for (FSquadSupply& Squad : SquadSupplies)
	{
		TArray<ASoldier*> Soldiers = SquadSoldiers(World, Team, Squad.SquadId);
		if (Soldiers.IsEmpty())
		{
			continue;
		}
		auto HasGun = [this](const ASoldier* S)
		{
			return GetFittedCount(S, ESupplyItem::MachineGun) + GetFittedCount(S, ESupplyItem::SubmachineGun) > 0;
		};
		TSet<const ASoldier*> GivenGun;
		for (const ESupplyItem Gun : { ESupplyItem::MachineGun, ESupplyItem::SubmachineGun })
		{
			UWeaponData* Weapon = GM ? GM->GetSupplyWeapon(Gun, Team) : nullptr;
			for (int32& Left = Squad.Stash[ItemIndex(Gun)]; Left > 0 && Weapon; --Left)
			{
				// The lowest-numbered rifleman; soldier 1 (the squad leader) only if no one else is left.
				ASoldier* Pick = nullptr;
				for (ASoldier* S : Soldiers)
				{
					if (!HasGun(S) && !GivenGun.Contains(S) && (!Pick || Pick->GetSquadNumber() == 1))
					{
						Pick = S;
					}
				}
				if (!Pick)
				{
					break; // Every soldier has a gun: the rest go to the crate below.
				}
				Pick->EquipStartingWeapon(Weapon);
				GivenGun.Add(Pick);
			}
			SupplyPool[ItemIndex(Gun)] += Squad.Stash[ItemIndex(Gun)];
			Squad.Stash[ItemIndex(Gun)] = 0;
		}
		for (const ESupplyItem Item : { ESupplyItem::AmmoPack, ESupplyItem::Grenade, ESupplyItem::Medkit, ESupplyItem::C4 })
		{
			for (int32 N = 0; Squad.Stash[ItemIndex(Item)] > 0; ++N)
			{
				ApplyItem(*Soldiers[N % Soldiers.Num()], Item, 1);
				Squad.Stash[ItemIndex(Item)] -= 1;
			}
		}
	}

	// ---- Leftovers into the DZ's supply crate (C4 can't be looted yet, GDD §13.3, so it is lost).
	FLootInventory Crate;
	for (const ESupplyItem Gun : { ESupplyItem::MachineGun, ESupplyItem::SubmachineGun })
	{
		UWeaponData* Weapon = GM ? GM->GetSupplyWeapon(Gun, Team) : nullptr;
		for (int32 N = 0; Weapon && N < SupplyPool[ItemIndex(Gun)]; ++N)
		{
			const int32 Rounds = Weapon->GetStartingRounds(0);
			FLootWeapon& W = Crate.Weapons.AddDefaulted_GetRef();
			W.Weapon = Weapon;
			W.LoadedRounds = FMath::Min(Weapon->MagazineCapacity, Rounds);
			Crate.AddAmmo(Weapon, FMath::Max(0, Rounds - W.LoadedRounds));
		}
	}
	if (TeamRifle && SupplyPool[ItemIndex(ESupplyItem::AmmoPack)] > 0)
	{
		Crate.AddAmmo(TeamRifle, TeamRifle->GetAmmoPackRounds() * SupplyPool[ItemIndex(ESupplyItem::AmmoPack)]);
	}
	Crate.Grenades += SupplyPool[ItemIndex(ESupplyItem::Grenade)];
	Crate.Medkits += SupplyPool[ItemIndex(ESupplyItem::Medkit)];
	if (!Crate.IsEmpty())
	{
		AGridManager* Grid = AGridManager::Find(this);
		const ADeploymentZone* Zone = ADeploymentZone::FindForTeam(this, Team);
		if (Grid && Zone)
		{
			// The open cell nearest the DZ's centre.
			const TArray<FIntPoint> Cells = Zone->GetCells();
			FVector2D Centre(0.f, 0.f);
			for (const FIntPoint& C : Cells)
			{
				Centre += FVector2D(C);
			}
			Centre /= FMath::Max(1, Cells.Num());
			FIntPoint Best = Cells.Num() > 0 ? Cells[0] : FIntPoint::ZeroValue;
			float BestDist = TNumericLimits<float>::Max();
			for (const FIntPoint& C : Cells)
			{
				const float D = FVector2D::DistSquared(FVector2D(C), Centre);
				if (!Grid->IsCellBlockedByCover(C) && D < BestDist)
				{
					Best = C;
					BestDist = D;
				}
			}
			if (ALootPile* Pile = ALootPile::FindOrSpawnAt(*Grid, Best))
			{
				Pile->bSupplyCrate = true;
				Pile->Contents.Weapons.Append(Crate.Weapons);
				for (const FLootAmmo& A : Crate.Ammo)
				{
					Pile->Contents.AddAmmo(A.Weapon, A.Rounds);
				}
				Pile->Contents.Grenades += Crate.Grenades;
				Pile->Contents.Medkits += Crate.Medkits;
				Pile->OnContentsChanged();
				UE_LOG(LogSquadSupply, Log, TEXT("%s supply crate at (%d, %d): %d guns, %d grenades, %d medkits."),
					Team == ESquadTeam::Allies ? TEXT("Allied") : TEXT("Axis"), Best.X, Best.Y, Crate.Weapons.Num(), Crate.Grenades, Crate.Medkits);
			}
		}
	}

	SupplyPool.Init(0, SquadSupply::NumItems);
	SupplyFits.Reset();
	ForceNetUpdate();
}
