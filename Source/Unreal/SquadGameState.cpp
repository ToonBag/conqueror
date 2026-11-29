#include "SquadGameState.h"

#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

void ASquadGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASquadGameState, bVPHeld);
	DOREPLIFETIME(ASquadGameState, VPHoldingTeam);
	DOREPLIFETIME(ASquadGameState, VPHoldElapsed);
	DOREPLIFETIME(ASquadGameState, VPHoldRequired);
	DOREPLIFETIME(ASquadGameState, WinningTeam);
	DOREPLIFETIME(ASquadGameState, VictoryReason);
	DOREPLIFETIME(ASquadGameState, bBallistics);
	DOREPLIFETIME(ASquadGameState, KillPoints);
	DOREPLIFETIME(ASquadGameState, VPPoints);
	DOREPLIFETIME(ASquadGameState, MatchElapsed);
	DOREPLIFETIME(ASquadGameState, MatchTimeLimit);
	DOREPLIFETIME(ASquadGameState, Debrief);
	DOREPLIFETIME(ASquadGameState, Phase);
	DOREPLIFETIME(ASquadGameState, DeploymentTimeLeft);
	DOREPLIFETIME(ASquadGameState, ReadyCount);
	DOREPLIFETIME(ASquadGameState, PlayerCount);
}

void ASquadGameState::SetPhase(EMatchPhase InPhase)
{
	if (HasAuthority() && Phase != InPhase)
	{
		Phase = InPhase;
		ForceNetUpdate();
	}
}

void ASquadGameState::SetDeploymentStatus(float TimeLeft, int32 AlliedReady, int32 AlliedPlayers, int32 AxisReady, int32 AxisPlayers)
{
	if (!HasAuthority())
	{
		return;
	}
	DeploymentTimeLeft = FMath::Max(0.f, TimeLeft);
	ReadyCount[0] = static_cast<uint8>(FMath::Clamp(AlliedReady, 0, 255));
	PlayerCount[0] = static_cast<uint8>(FMath::Clamp(AlliedPlayers, 0, 255));
	ReadyCount[1] = static_cast<uint8>(FMath::Clamp(AxisReady, 0, 255));
	PlayerCount[1] = static_cast<uint8>(FMath::Clamp(AxisPlayers, 0, 255));
}

bool ASquadGameState::IsDeploymentPhase(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const ASquadGameState* GS = World ? World->GetGameState<ASquadGameState>() : nullptr;
	return GS && GS->IsDeployment();
}

void ASquadGameState::SetDebrief(const FMatchDebrief& InDebrief)
{
	if (HasAuthority())
	{
		Debrief = InDebrief;
		Debrief.bValid = true;
		OnRep_Debrief();
		ForceNetUpdate();
	}
}

void ASquadGameState::OnRep_Debrief()
{
	DebriefReceivedTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
}

void ASquadGameState::AddKillPoints(ESquadTeam Team, float Points)
{
	if (HasAuthority() && !IsMatchOver())
	{
		KillPoints[TeamIndex(Team)] += Points;
		ForceNetUpdate();
	}
}

void ASquadGameState::AddVPPoints(ESquadTeam Team, float Points)
{
	if (HasAuthority() && !IsMatchOver())
	{
		VPPoints[TeamIndex(Team)] += Points;
	}
}

void ASquadGameState::SetMatchClock(float Elapsed, float Limit)
{
	if (HasAuthority())
	{
		MatchElapsed = Elapsed;
		MatchTimeLimit = FMath::Max(0.f, Limit);
	}
}

void ASquadGameState::AddKill(const FKillFeedEntry& Entry)
{
	if (HasAuthority())
	{
		MulticastKill(Entry);
	}
}

void ASquadGameState::SetVPHold(bool bHolding, ESquadTeam HoldingTeam, float Elapsed, float Required)
{
	if (HasAuthority())
	{
		bVPHeld = bHolding;
		VPHoldingTeam = HoldingTeam;
		VPHoldElapsed = bHolding ? Elapsed : 0.f;
		VPHoldRequired = Required;
	}
}

void ASquadGameState::SetMatchResult(ESquadTeam Winner, EVictoryReason Reason)
{
	if (HasAuthority() && !IsMatchOver())
	{
		WinningTeam = Winner;
		VictoryReason = Reason;
		ForceNetUpdate();
	}
}

void ASquadGameState::MulticastKill_Implementation(const FKillFeedEntry& Entry)
{
	FKillFeedItem& Item = KillFeed.AddDefaulted_GetRef();
	Item.Entry = Entry;
	Item.ReceivedTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	if (KillFeed.Num() > MaxStoredKills)
	{
		KillFeed.RemoveAt(0, KillFeed.Num() - MaxStoredKills);
	}

	const FString Who = [](const FKillFeedPlayer& P)
	{
		return FString::Printf(TEXT("%s%s %s"), *P.Rank, P.Regiment.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *P.Regiment), *P.Name);
	}(Entry.Killer);
	UE_LOG(LogTemp, Log, TEXT("KILL: %s -> %s %s (%s%s, %.1f%%)"), *Who, *Entry.Victim.Rank, *Entry.Victim.Name,
		Entry.Method == EKillMethod::Grenade ? TEXT("grenade") : Entry.Method == EKillMethod::C4 ? TEXT("C4") : *Entry.WeaponName,
		Entry.bBledOut ? TEXT(", bled out") : TEXT(""), Entry.ChancePercent);
}
