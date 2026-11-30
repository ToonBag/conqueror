// Pre-deployment phase (GDD §10.7): the teams wait in their DZs while the CO / XO hand out the supply pool and
// everyone fits their squads; the match proper starts when the timer runs out (sooner once everyone is ready).

#include "SquadGameMode.h"

#include "GridManager.h"
#include "Soldier.h"
#include "SquadGameState.h"
#include "SquadMatchStats.h"
#include "SquadPlayerController.h"
#include "SquadPlayerState.h"
#include "TacticalPlan.h"
#include "WeaponData.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadDeploy, Log, All);

namespace
{
	TAutoConsoleVariable<float> CVarDeployTime(
		TEXT("squad.DeployTime"), -1.f,
		TEXT("GDD 10.7: seconds of pre-deployment. Below 0 (default): the map's DeploymentTime, else the game mode's 180 s. 0: skip it."),
		ECVF_Default);

	/** Default per-squad supply rates (GDD §10.7) when the map sets none. */
	TArray<FSupplyRate> DefaultSupplyRates()
	{
		auto Rate = [](ESupplyItem Item, float PerSquad) { FSupplyRate R; R.Item = Item; R.PerSquad = PerSquad; return R; };
		return {
			Rate(ESupplyItem::MachineGun, 0.4f),
			Rate(ESupplyItem::SubmachineGun, 0.6f),
			Rate(ESupplyItem::AmmoPack, 2.f),
			Rate(ESupplyItem::Grenade, 2.f),
			Rate(ESupplyItem::Medkit, 1.f),
			Rate(ESupplyItem::C4, 0.4f),
		};
	}
}

UWeaponData* ASquadGameMode::GetSupplyWeapon(ESupplyItem Item, ESquadTeam Team) const
{
	const bool bAllies = Team == ESquadTeam::Allies;
	switch (Item)
	{
	case ESupplyItem::MachineGun:    return (bAllies ? AlliedTestMachineGun : AxisTestMachineGun).LoadSynchronous();
	case ESupplyItem::SubmachineGun: return (bAllies ? AlliedTestSubmachineGun : AxisTestSubmachineGun).LoadSynchronous();
	default:                         return nullptr;
	}
}

float ASquadGameMode::GetDeploymentTime() const
{
	const float Override = CVarDeployTime.GetValueOnGameThread();
	if (Override >= 0.f)
	{
		return Override;
	}
	if (const AGridManager* Grid = AGridManager::Find(this); Grid && Grid->DeploymentTime > 0.f)
	{
		return Grid->DeploymentTime;
	}
	return DeploymentTime;
}

TArray<int32> ASquadGameMode::BuildSupplyPool(int32 NumSquads) const
{
	TArray<int32> Pool;
	Pool.SetNumZeroed(SquadSupply::NumItems);
	const AGridManager* Grid = AGridManager::Find(this);
	const TArray<FSupplyRate> Rates = Grid && Grid->SupplyRates.Num() > 0 ? Grid->SupplyRates : DefaultSupplyRates();
	for (const FSupplyRate& Rate : Rates)
	{
		const int32 I = static_cast<int32>(Rate.Item);
		if (Pool.IsValidIndex(I))
		{
			// A small epsilon so 0.4 x 5 squads is 2, not 1.999...
			Pool[I] += FMath::FloorToInt(FMath::Max(0.f, Rate.PerSquad) * NumSquads + KINDA_SMALL_NUMBER);
		}
	}
	return Pool;
}

void ASquadGameMode::BeginDeployment()
{
	bInDeployment = true;
	DeploymentLeft = GetDeploymentTime();
	if (ASquadGameState* GS = GetGameState<ASquadGameState>())
	{
		GS->SetPhase(EMatchPhase::Deployment);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ASquadPlayerState* PS = It->Get() ? It->Get()->GetPlayerState<ASquadPlayerState>() : nullptr)
		{
			PS->bDeployReady = false;
		}
	}
	UpdateTacticalRoles(); // So the CO / XO hold their roles from the first frame of the phase.

	for (const ESquadTeam Team : { ESquadTeam::Allies, ESquadTeam::Axis })
	{
		ATacticalPlan* Plan = ATacticalPlan::FindForTeam(this, Team);
		const TArray<int32> SquadIds = GetSquadIds(Team);
		if (!Plan || SquadIds.IsEmpty())
		{
			continue;
		}
		UWeaponData* Rifle = nullptr;
		for (TActorIterator<ASoldier> It(GetWorld()); It && !Rifle; ++It)
		{
			if (It->Team == Team && It->GetInventory().Weapons.Num() > 0)
			{
				Rifle = It->GetInventory().Weapons[0].Weapon;
			}
		}
		Plan->OpenSupply(BuildSupplyPool(SquadIds.Num()), SquadIds, Rifle);

		bool bHasPlayer = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const ASquadPlayerController* PC = Cast<ASquadPlayerController>(It->Get());
			bHasPlayer |= PC && PC->PlayerTeam == Team;
		}
		if (!bHasPlayer)
		{
			Plan->ShareOutEvenly(); // No CO to hand it out: every bot squad gets an even share.
		}
	}
	UE_LOG(LogSquadDeploy, Log, TEXT("Pre-deployment starts: %.0f s (squad.DeployTime)."), DeploymentLeft);
}

void ASquadGameMode::TickDeployment(float DeltaSeconds)
{
	int32 Ready[2] = { 0, 0 };
	int32 Players[2] = { 0, 0 };
	TMap<ESquadTeam, ATacticalPlan*> Plans;
	for (const ESquadTeam Team : { ESquadTeam::Allies, ESquadTeam::Axis })
	{
		Plans.Add(Team, ATacticalPlan::FindForTeam(this, Team));
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const ASquadPlayerController* PC = Cast<ASquadPlayerController>(It->Get());
		const ASquadPlayerState* PS = PC ? PC->GetPlayerState<ASquadPlayerState>() : nullptr;
		if (!PS)
		{
			continue;
		}
		const int32 T = PC->PlayerTeam == ESquadTeam::Axis ? 1 : 0;
		++Players[T];
		Ready[T] += PS->bDeployReady ? 1 : 0;
		if (ATacticalPlan* Plan = Plans.FindRef(PC->PlayerTeam))
		{
			Plan->SetSquadCommander(PC->PlayerSquadId, PS->GetPlayerName());
		}
	}

	const bool bAllReady = Players[0] + Players[1] > 0 && Ready[0] == Players[0] && Ready[1] == Players[1];
	if (bAllReady && DeploymentLeft > DeploymentFinalCountdown)
	{
		DeploymentLeft = DeploymentFinalCountdown;
		UE_LOG(LogSquadDeploy, Log, TEXT("Every player is ready: deploying in %.0f s."), DeploymentLeft);
	}
	DeploymentLeft -= DeltaSeconds;
	if (ASquadGameState* GS = GetGameState<ASquadGameState>())
	{
		GS->SetDeploymentStatus(DeploymentLeft, Ready[0], Players[0], Ready[1], Players[1]);
	}
	if (DeploymentLeft <= 0.f)
	{
		EndDeployment();
	}
}

void ASquadGameMode::EndDeployment()
{
	for (const ESquadTeam Team : { ESquadTeam::Allies, ESquadTeam::Axis })
	{
		if (ATacticalPlan* Plan = ATacticalPlan::FindForTeam(this, Team))
		{
			Plan->CloseSupply();
		}
	}
	bInDeployment = false;
	UE_LOG(LogSquadDeploy, Log, TEXT("Pre-deployment over: the match starts."));
	BeginCombat();
}

void ASquadGameMode::BeginCombat()
{
	if (ASquadGameState* GS = GetGameState<ASquadGameState>())
	{
		GS->SetPhase(EMatchPhase::Combat);
	}
	// GDD §10.7: the moves out of the DZ queued during pre-deployment start now (the DZ lock is off).
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ASquadPlayerController* PC = Cast<ASquadPlayerController>(It->Get()))
		{
			PC->LaunchDeployMoves();
		}
	}
	if (USquadMatchStats* Stats = GetWorld()->GetSubsystem<USquadMatchStats>())
	{
		Stats->OnMatchStarted(MatchSeed, NumSquadsPerTeam);
	}
	BeginDebrief();
}
