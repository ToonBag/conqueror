#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "SquadLobbyServerLink.generated.h"

class FJsonObject;
class UWorld;

/** One player the lobby service sent to this server's match. */
struct FLobbyAssignedPlayer
{
	FString Id;
	FString Name;
	/** 0 or 1: index into the level's teams (ASquadGameMode::GetSquadTeams). */
	int32 Team = 0;
	FString Ticket;
};

/** The match the lobby service handed this server (GDD §3.4.1). */
struct FLobbyAssignment
{
	FString MatchId;
	FString Mode;
	FString Map;
	int32 PerSide = 1;
	TArray<FLobbyAssignedPlayer> Players;
};

/**
 * Dedicated server side of the lobby service (GDD §14.5), active only when started with -Lobby=http://host:port
 * (optional -LobbyKey=, -LobbyAddress= for the address players should connect to).
 *
 * Registers, then heartbeats every second. When the reply carries a new match, sets squad.SquadsPerTeam /
 * squad.MinPlayers for it and travels to its map; once that map is loaded it reports ready (the service then sends the
 * players). ASquadGameMode admits only ticketed players (FindTicket), puts them on their teams, and at the end calls
 * OnMatchOver, which sends everyone back to the lobby and frees the server.
 */
UCLASS()
class UNREAL_API USquadLobbyServerLink : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static USquadLobbyServerLink* Get(const UObject* WorldContextObject);

	/** This server takes its matches from the lobby service. */
	bool IsActive() const { return bActive; }
	/** The current match's player for a ticket, or null (no match, or not one of its tickets). */
	const FLobbyAssignedPlayer* FindTicket(const FString& Ticket) const;
	/** Seconds since the server reported ready for its current match; negative if it has none. */
	double GetSecondsSinceReady() const;
	/** The match is over (result shown, everyone left, or nobody came): back to the lobby, server free. */
	void OnMatchOver();

private:
	enum class EState : uint8 { Unregistered, Idle, Loading, InMatch };

	bool Tick(float DeltaTime);
	void Register();
	void Heartbeat();
	void ApplyAssignment(const FJsonObject& Json);
	void OnPostLoadMap(UWorld* World);
	void Post(const FString& Path, const TSharedRef<FJsonObject>& Body, TFunction<void(int32 Code, TSharedPtr<FJsonObject> Reply)> OnDone);
	static void SetCVar(const TCHAR* Name, int32 Value);

	bool bActive = false;
	FString Url;
	FString Key = TEXT("dev");
	FString PublicAddress;
	int32 Port = 7777;
	FString ServerId;
	EState State = EState::Unregistered;
	bool bRequestInFlight = false;
	double NextBeatAt = 0.0;
	/** InMatch: when the server reported ready. */
	double ReadyAt = 0.0;
	TOptional<FLobbyAssignment> Assignment;
	/** The last match this server finished: a heartbeat reply sent before the service heard it may still carry it. */
	FString FinishedMatchId;
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle PostLoadMapHandle;
};
