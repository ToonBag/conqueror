// Pre-deployment requests from the player (GDD §10.7). The server checks everything; the plan actor applies it.

#include "SquadPlayerController.h"

#include "Soldier.h"
#include "SquadGameState.h"
#include "SquadHUD.h"
#include "SquadPlayerState.h"
#include "SquadUIStyle.h"
#include "TacticalPlan.h"

namespace
{
	bool IsValidItem(ESupplyItem Item)
	{
		return static_cast<int32>(Item) >= 0 && static_cast<int32>(Item) < SquadSupply::NumItems;
	}
}

void ASquadPlayerController::ServerAssignSupply_Implementation(ESupplyItem Item, int32 SquadId, int32 Delta)
{
	ATacticalPlan* Plan = GetTacticalPlan();
	if (Plan && IsValidItem(Item) && (Delta == 1 || Delta == -1))
	{
		Plan->AssignSupply(GetSquadPlayerState(), Item, SquadId, Delta);
	}
}

void ASquadPlayerController::ServerFitSupply_Implementation(ASoldier* Soldier, ESupplyItem Item, int32 Delta)
{
	ATacticalPlan* Plan = GetTacticalPlan();
	if (Plan && Soldier && IsValidItem(Item) && (Delta == 1 || Delta == -1))
	{
		Plan->FitSupply(GetSquadPlayerState(), PlayerSquadId, Soldier, Item, Delta);
	}
}

void ASquadPlayerController::ServerReturnSupply_Implementation(ESupplyItem Item)
{
	ATacticalPlan* Plan = GetTacticalPlan();
	if (Plan && IsValidItem(Item))
	{
		Plan->ReturnSupply(GetSquadPlayerState(), PlayerSquadId, Item);
	}
}

void ASquadPlayerController::ServerSetDeployReady_Implementation(bool bReady)
{
	ASquadPlayerState* PS = GetSquadPlayerState();
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	// Un-readying is refused once the last 10 s countdown has started (GDD §10.7).
	if (PS && GS && GS->IsDeployment() && (bReady || GS->GetDeploymentTimeLeft() > 10.f) && PS->bDeployReady != bReady)
	{
		PS->bDeployReady = bReady;
		PS->ForceNetUpdate();
	}
}

void ASquadPlayerController::ClientSupplyNotice_Implementation(const FString& Text)
{
	UE_LOG(LogTemp, Log, TEXT("Supply: %s"), *Text);
	if (ASquadHUD* SquadHUD = Cast<ASquadHUD>(GetHUD()))
	{
		SquadHUD->AddNotice(Text, SquadUI::Accent);
	}
}

FString ASquadPlayerController::GetSupplySummary() const
{
	const ATacticalPlan* Plan = GetTacticalPlan();
	if (!Plan)
	{
		return TEXT("no plan");
	}
	auto Join = [](const TArray<int32>& Values)
	{
		FString Out;
		for (int32 I = 0; I < Values.Num(); ++I)
		{
			Out += (I ? TEXT(",") : TEXT("")) + FString::FromInt(Values[I]);
		}
		return Out;
	};
	const FSquadSupply* Mine = Plan->FindSquadSupply(PlayerSquadId);
	return FString::Printf(TEXT("open=%d pool=%s stash=%s fits=%d"), Plan->IsSupplyOpen() ? 1 : 0, *Join(Plan->GetSupplyPool()),
		Mine ? *Join(Mine->Stash) : TEXT("-"), Plan->GetSupplyFits().Num());
}

// ------------------------------------------------------------------------------------------------ Queued moves out of the DZ

const FDeployMove* ASquadPlayerController::FindDeployMove(const ASoldier* Soldier) const
{
	return Soldier ? DeployMoves.FindByPredicate([Soldier](const FDeployMove& M) { return M.Soldier == Soldier; }) : nullptr;
}

void ASquadPlayerController::SetDeployMove(ASoldier* Soldier, FIntPoint Cell, TArray<FIntPoint>&& Path)
{
	if (!HasAuthority() || !Soldier)
	{
		return;
	}
	FDeployMove* Move = const_cast<FDeployMove*>(FindDeployMove(Soldier));
	if (!Move)
	{
		Move = &DeployMoves.AddDefaulted_GetRef();
		Move->Soldier = Soldier;
	}
	Move->Cell = Cell;
	Move->Path = MoveTemp(Path);
	ForceNetUpdate();
}

void ASquadPlayerController::ClearDeployMove(const ASoldier* Soldier)
{
	if (HasAuthority() && DeployMoves.RemoveAll([Soldier](const FDeployMove& M) { return M.Soldier == Soldier || !M.Soldier; }) > 0)
	{
		ForceNetUpdate();
	}
}

void ASquadPlayerController::LaunchDeployMoves()
{
	if (!HasAuthority() || DeployMoves.IsEmpty())
	{
		return;
	}
	const TArray<FDeployMove> Moves = MoveTemp(DeployMoves);
	DeployMoves.Reset();
	ForceNetUpdate();

	// One group order (GDD §4.3): each soldier's cohesion is checked against where its mates are heading.
	TMap<const ASoldier*, FIntPoint> Plan;
	for (const FDeployMove& Move : Moves)
	{
		if (Move.Soldier && !Move.Soldier->IsDead())
		{
			Plan.Add(Move.Soldier, Move.Cell);
		}
	}
	int32 Started = 0;
	for (const TPair<const ASoldier*, FIntPoint>& Pair : Plan)
	{
		ASoldier* Soldier = const_cast<ASoldier*>(Pair.Key);
		Started += Soldier->MoveToCellInGroup(Pair.Value, Plan.Num() > 1 ? Plan : TMap<const ASoldier*, FIntPoint>()) ? 1 : 0;
	}
	UE_LOG(LogTemp, Log, TEXT("Deploy moves: %d of %d soldiers of squad %d set off out of the DZ."), Started, Plan.Num(), PlayerSquadId);
}

FString ASquadPlayerController::GetDeployMoveSummary() const
{
	FString Out;
	for (const FDeployMove& Move : DeployMoves)
	{
		Out += FString::Printf(TEXT("%s%d:(%d,%d)/%d"), Out.IsEmpty() ? TEXT("") : TEXT(" "),
			Move.Soldier ? Move.Soldier->GetSquadNumber() : 0, Move.Cell.X, Move.Cell.Y, Move.Path.Num());
	}
	return Out.IsEmpty() ? TEXT("none") : Out;
}
