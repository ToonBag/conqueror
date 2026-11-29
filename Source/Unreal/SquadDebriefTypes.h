#pragma once

#include "CoreMinimal.h"
#include "SquadTypes.h"
#include "SquadDebriefTypes.generated.h"

/**
 * Debrief data (GDD §11.4): what the end-of-match screen shows. The server builds it during the match
 * (ASquadGameMode) and hands it to ASquadGameState only when the match ends, so nothing here leaks to clients
 * mid-match.
 */

/** One squad's match, as the debrief's squad tables show it. */
USTRUCT(BlueprintType)
struct FSquadDebriefRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Debrief") ESquadTeam Team = ESquadTeam::Allies;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 SquadId = 0;
	/** Commanding player's name, or "Bot squad N". */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Name;
	/** Rank abbreviation from ELO (GDD §12.1); empty for bots. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Rank;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Regiment;
	/** "CO", "XO" or empty, as at the end of the match (GDD §13.1). */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Role;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") bool bBot = true;
	/** Enemy soldiers this squad killed. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 Kills = 0;
	/** Friendly soldiers this squad killed (own squad or team-mates'). */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 TeamKills = 0;
	/** Soldiers of this squad that died. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 Losses = 0;
	/** Victory Point captures this squad took part in (a soldier of it was in the zone when it changed hands). */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 Captures = 0;
	/** Kill points its kills earned the team (GDD §11.3: kills x PointsPerKill). */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 KillPoints = 0;
	/** Player's ELO when the match ended (GDD §12.1). */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 Elo = 0;
	/** ELO change from this match (GDD §14.4). Only meaningful when bEloKnown. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 EloChange = 0;
	/** False until the post-match ELO service exists (GDD §14.4): the debrief shows "pending". */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") bool bEloKnown = false;
};

/** Points one Victory Point gave each team (GDD §11.3). */
USTRUCT(BlueprintType)
struct FVPDebriefRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Name;
	/** Indexed Allies, Axis. */
	UPROPERTY() float Points[2] = { 0.f, 0.f };
	UPROPERTY() float OwnedSeconds[2] = { 0.f, 0.f };
	UPROPERTY() int32 Captures[2] = { 0, 0 };
};

/** The state of the match at one moment, for the progression graph. */
USTRUCT(BlueprintType)
struct FMatchTimelineSample
{
	GENERATED_BODY()

	/** Seconds since the match started. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") float Time = 0.f;
	/** Exact (fractional) team scores, indexed Allies, Axis. */
	UPROPERTY() float Score[2] = { 0.f, 0.f };
	/** Soldiers still alive per team. */
	UPROPERTY() uint8 Alive[2] = { 0, 0 };
	/** Victory Points owned per team. */
	UPROPERTY() uint8 VPsOwned[2] = { 0, 0 };
};

UENUM(BlueprintType)
enum class EMatchEventType : uint8
{
	Kill,
	TeamKill,
	Capture
};

/** Something that happened, marked on the progression graph. */
USTRUCT(BlueprintType)
struct FMatchTimelineEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Debrief") float Time = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") EMatchEventType Type = EMatchEventType::Kill;
	/** The team that gained from it: the killer's enemy-of-victim team for kills (who scored), the capturer. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") ESquadTeam Team = ESquadTeam::Allies;
	/** Short text, e.g. "VP B" or the victim's name. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString Label;
};

/** Everything the debrief shows, replicated once when the match ends. */
USTRUCT(BlueprintType)
struct FMatchDebrief
{
	GENERATED_BODY()

	/** Set when the server has filled it in. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") bool bValid = false;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") FString MapName;
	/** Seconds the match lasted. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") float Duration = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") int32 PointsPerKill = 4;
	/** Seconds before a dedicated server loads the next match (squad.RestartAfterMatch), 0: it doesn't. */
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") float RestartDelay = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") TArray<FSquadDebriefRecord> Squads;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") TArray<FVPDebriefRecord> VPs;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") TArray<FMatchTimelineSample> Timeline;
	UPROPERTY(BlueprintReadOnly, Category = "Debrief") TArray<FMatchTimelineEvent> Events;
};
