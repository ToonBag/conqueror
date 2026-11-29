// Debrief recording (GDD §11.4): the server keeps per-squad, per-VP and over-time records during the match and
// publishes them to ASquadGameState when it ends, so clients learn nothing from them mid-match.

#include "SquadGameMode.h"

#include "Soldier.h"
#include "SquadGameState.h"
#include "SquadPlayerController.h"
#include "SquadPlayerState.h"
#include "TacticalPlanTypes.h"
#include "VictoryPoint.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	int32 DebriefTeamIndex(ESquadTeam Team) { return Team == ESquadTeam::Axis ? 1 : 0; }

	/** "SmallHouse" -> "Small House". */
	FString PrettyMapName(const FString& Raw)
	{
		FString Out;
		for (int32 I = 0; I < Raw.Len(); ++I)
		{
			const TCHAR C = Raw[I];
			if (I > 0 && FChar::IsUpper(C) && FChar::IsLower(Raw[I - 1]))
			{
				Out.AppendChar(TEXT(' '));
			}
			Out.AppendChar(C == TEXT('_') ? TEXT(' ') : C);
		}
		return Out;
	}

	/** Upper limit on recorded events, so the replicated debrief stays small in long matches. */
	constexpr int32 MaxDebriefEvents = 200;
}

FSquadDebriefRecord& ASquadGameMode::DebriefSquad(ESquadTeam Team, int32 SquadId)
{
	FSquadDebriefRecord& Record = DebriefSquads.FindOrAdd(SquadKey(Team, SquadId));
	Record.Team = Team;
	Record.SquadId = SquadId;
	return Record;
}

FVPDebriefRecord& ASquadGameMode::DebriefVP(const AVictoryPoint& VP)
{
	for (TPair<TWeakObjectPtr<const AVictoryPoint>, FVPDebriefRecord>& Pair : DebriefVPs)
	{
		if (Pair.Key.Get() == &VP)
		{
			return Pair.Value;
		}
	}
	TPair<TWeakObjectPtr<const AVictoryPoint>, FVPDebriefRecord>& Added = DebriefVPs.AddDefaulted_GetRef();
	Added.Key = &VP;
	Added.Value.Name = VP.PointName.ToString();
	return Added.Value;
}

void ASquadGameMode::BeginDebrief()
{
	DebriefSquads.Reset();
	DebriefVPs.Reset();
	DebriefTimeline.Reset();
	DebriefEvents.Reset();
	DebriefSampleTimer = 0.f;
	for (TActorIterator<ASoldier> It(GetWorld()); It; ++It)
	{
		DebriefSquad(It->Team, It->SquadId);
	}
	TArray<const AVictoryPoint*> VPs;
	for (TActorIterator<AVictoryPoint> It(GetWorld()); It; ++It)
	{
		VPs.Add(*It);
	}
	VPs.Sort([](const AVictoryPoint& A, const AVictoryPoint& B) { return A.PointName.ToString() < B.PointName.ToString(); });
	for (const AVictoryPoint* VP : VPs)
	{
		DebriefVP(*VP);
	}
	AddDebriefSample();
}

void ASquadGameMode::AddDebriefSample()
{
	FMatchTimelineSample& Sample = DebriefTimeline.AddDefaulted_GetRef();
	Sample.Time = MatchElapsed;
	if (const ASquadGameState* GS = GetGameState<ASquadGameState>())
	{
		for (const ESquadTeam Team : { ESquadTeam::Allies, ESquadTeam::Axis })
		{
			Sample.Score[DebriefTeamIndex(Team)] = GS->GetKillPoints(Team) + GS->GetVPPoints(Team);
		}
	}
	for (TActorIterator<ASoldier> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead())
		{
			uint8& Alive = Sample.Alive[DebriefTeamIndex(It->Team)];
			Alive = static_cast<uint8>(FMath::Min(255, Alive + 1));
		}
	}
	for (TActorIterator<AVictoryPoint> It(GetWorld()); It; ++It)
	{
		if (It->IsOwned())
		{
			++Sample.VPsOwned[DebriefTeamIndex(It->GetOwningTeam())];
		}
	}
}

void ASquadGameMode::TickDebrief(float DeltaSeconds)
{
	// VP points per VP, by the same rule as the score (GDD §11.3): the owner scores, contested or not.
	for (TActorIterator<AVictoryPoint> It(GetWorld()); It; ++It)
	{
		if (It->IsOwned())
		{
			FVPDebriefRecord& Record = DebriefVP(**It);
			const int32 T = DebriefTeamIndex(It->GetOwningTeam());
			Record.Points[T] += It->PointsPerMinute / 60.f * DeltaSeconds;
			Record.OwnedSeconds[T] += DeltaSeconds;
		}
	}
	DebriefSampleTimer += DeltaSeconds;
	if (DebriefSampleTimer >= DebriefSampleInterval)
	{
		DebriefSampleTimer -= DebriefSampleInterval;
		AddDebriefSample();
	}
}

void ASquadGameMode::RecordDebriefDeath(const ASoldier& Victim, const ASoldier* Killer)
{
	DebriefSquad(Victim.Team, Victim.SquadId).Losses++;
	const bool bTeamKill = Killer && Killer->Team == Victim.Team;
	if (Killer)
	{
		FSquadDebriefRecord& KillerSquad = DebriefSquad(Killer->Team, Killer->SquadId);
		if (bTeamKill)
		{
			KillerSquad.TeamKills++;
		}
		else
		{
			KillerSquad.Kills++;
			KillerSquad.KillPoints += FMath::RoundToInt(PointsPerKill);
		}
	}
	if (DebriefEvents.Num() < MaxDebriefEvents)
	{
		FMatchTimelineEvent& Event = DebriefEvents.AddDefaulted_GetRef();
		Event.Time = MatchElapsed;
		Event.Type = bTeamKill ? EMatchEventType::TeamKill : EMatchEventType::Kill;
		Event.Team = Victim.Team == ESquadTeam::Allies ? ESquadTeam::Axis : ESquadTeam::Allies; // Who scored (GDD §11.3).
		Event.Label = Victim.GetKillFeedIdentity().Name;
	}
}

void ASquadGameMode::OnVPCaptured(const AVictoryPoint& VP, ESquadTeam NewOwner, const TArray<int32>& CapturingSquads)
{
	if (!bMatchStarted || bMatchEnded)
	{
		return;
	}
	DebriefVP(VP).Captures[DebriefTeamIndex(NewOwner)]++;
	for (const int32 SquadId : CapturingSquads)
	{
		DebriefSquad(NewOwner, SquadId).Captures++;
	}
	if (DebriefEvents.Num() < MaxDebriefEvents)
	{
		FMatchTimelineEvent& Event = DebriefEvents.AddDefaulted_GetRef();
		Event.Time = MatchElapsed;
		Event.Type = EMatchEventType::Capture;
		Event.Team = NewOwner;
		Event.Label = FString::Printf(TEXT("VP %s"), *VP.PointName.ToString());
	}
}

void ASquadGameMode::PublishDebrief()
{
	ASquadGameState* GS = GetGameState<ASquadGameState>();
	if (!GS)
	{
		return;
	}
	AddDebriefSample();

	FMatchDebrief Debrief;
	Debrief.MapName = PrettyMapName(UGameplayStatics::GetCurrentLevelName(this, true));
	Debrief.Duration = MatchElapsed;
	Debrief.PointsPerKill = FMath::RoundToInt(PointsPerKill);
	if (GetNetMode() == NM_DedicatedServer)
	{
		if (const IConsoleVariable* Restart = IConsoleManager::Get().FindConsoleVariable(TEXT("squad.RestartAfterMatch")))
		{
			Debrief.RestartDelay = FMath::Max(0.f, Restart->GetFloat());
		}
	}

	// Names, ranks and roles of the squads players command; the rest are bots.
	for (TPair<int32, FSquadDebriefRecord>& Pair : DebriefSquads)
	{
		FSquadDebriefRecord& Record = Pair.Value;
		Record.bBot = true;
		Record.Name = FString::Printf(TEXT("Bot squad %d"), Record.SquadId + 1);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const ASquadPlayerController* PC = Cast<ASquadPlayerController>(It->Get());
		const ASquadPlayerState* PS = PC ? PC->GetPlayerState<ASquadPlayerState>() : nullptr;
		if (!PS)
		{
			continue;
		}
		FSquadDebriefRecord& Record = DebriefSquad(PC->PlayerTeam, PC->PlayerSquadId);
		if (!Record.bBot)
		{
			continue; // Two players sharing a squad (more players than squads): the first keeps it.
		}
		Record.bBot = false;
		Record.Name = PS->GetPlayerName();
		Record.Rank = PS->GetRankAbbreviation();
		Record.Regiment = PS->RegimentTag;
		Record.Role = PS->TacticalRole == ETacticalRole::CO ? TEXT("CO") : PS->TacticalRole == ETacticalRole::XO ? TEXT("XO") : TEXT("");
		Record.Elo = PS->Elo;
		Record.bEloKnown = false; // TODO (GDD §14.4): fill in from the post-match ELO service.
	}

	DebriefSquads.GenerateValueArray(Debrief.Squads);
	Debrief.Squads.Sort([](const FSquadDebriefRecord& A, const FSquadDebriefRecord& B)
	{
		return A.Team != B.Team ? A.Team < B.Team : A.SquadId < B.SquadId;
	});
	for (const TPair<TWeakObjectPtr<const AVictoryPoint>, FVPDebriefRecord>& Pair : DebriefVPs)
	{
		Debrief.VPs.Add(Pair.Value);
	}
	Debrief.Timeline = DebriefTimeline;
	Debrief.Events = DebriefEvents;
	GS->SetDebrief(Debrief);
}
