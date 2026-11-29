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
