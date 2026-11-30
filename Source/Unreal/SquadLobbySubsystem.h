#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "SquadLobbySubsystem.generated.h"

class IWebSocket;
class FJsonObject;

/** A player as the lobby service describes them (GDD §3). */
struct FLobbyPlayer
{
	FString Id;
	FString Name;
	FString Rank;
	/** "In lobby", "In queue" or "In match". */
	FString Status;
	int32 Elo = 100;
};

/** The player's party (GDD §3.4) and its search (§3.4.1). */
struct FLobbyParty
{
	FString Id;
	FString LeaderId;
	int32 MaxSize = 32;
	TArray<FLobbyPlayer> Members;
	bool bQueued = false;
	/** "opens" / "ranked". */
	FString QueueMode;
	/** "searching", "waiting_server" or "found". */
	FString QueueState;
	/** The map the search asked for (a map path), or empty for any map. */
	FString QueueMap;
	/** FPlatformTime::Seconds() when the search started. */
	double QueueStart = 0.0;
};

struct FLobbyInvite
{
	FString Id;
	FString From;
	int32 PartySize = 1;
	double ExpiresAt = 0.0;
};

struct FLobbyNotice
{
	FString Text;
	/** "info", "warn" or "error". */
	FString Level;
	double Time = 0.0;
};

enum class ELobbyConnection : uint8
{
	Offline,
	Connecting,
	Online,
	/** The service refused the sign-in (bad name or build); see GetStatusText. */
	Refused
};

/**
 * Client side of the lobby service (GDD §3, §14.5). Lives on the game instance, so its WebSocket stays open through
 * matches (presence and invites keep working) and comes back on the main menu. Holds the latest state the service
 * sent (profile, party, invites, notices); USquadLobbyWidget draws it and calls the actions below. When the service
 * says a match is ready, travels to its server with the ticket.
 *
 * Service address: -Lobby=ws://host:port on the command line, else LobbyUrl in [/Script/Unreal.SquadLobby]
 * (DefaultGame.ini). Name: -PlayerName= (signs in at once), else the saved one from the SETTINGS tab.
 * Dev console: squad.Lobby.SignIn <name>; squad.Lobby invite <name> | accept | decline | leave | kick <name> |
 * queue <opens|ranked> | cancel. -LobbyAuto="invite Bravo; queue opens" runs those once signed in (tests).
 */
UCLASS()
class UNREAL_API USquadLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static USquadLobbySubsystem* Get(const UObject* WorldContextObject);

	// ---- Connection.
	/** Signs in (or switches) to Name and keeps reconnecting while signed in. Saves the name for next time. */
	void SignIn(const FString& Name);
	void SignOut();
	ELobbyConnection GetConnection() const { return Connection; }
	/** Signed in (or trying to be): SignIn was called and SignOut / a refusal hasn't ended it. */
	bool WantsOnline() const { return bWantOnline; }
	const FString& GetStatusText() const { return StatusText; }
	const FString& GetLobbyUrl() const { return LobbyUrl; }
	/** The name saved in GameUserSettings.ini (empty if none). */
	FString GetSavedName() const;
	/** Signs in with the saved or command-line name, if any and not already signed in (the main menu calls it). */
	void AutoSignIn();

	// ---- State.
	const FLobbyPlayer& GetMe() const { return Me; }
	const FLobbyParty& GetParty() const { return Party; }
	const TArray<FLobbyInvite>& GetInvites() const { return Invites; }
	const TArray<FLobbyNotice>& GetNotices() const { return Notices; }
	bool IsLeader() const { return Connection == ELobbyConnection::Online && Party.LeaderId == Me.Id; }
	/** Bumped on every change, so widgets can tell when to rebuild. */
	int32 GetRevision() const { return Revision; }
	/** Adds a local notice (e.g. why joining a server failed). */
	void AddNotice(const FString& Text, const FString& Level = TEXT("info"));

	// ---- Map choice (GDD §3.4.1): the leader's pick for the next search; empty = any map.
	/** The service's map pool (map paths), sent on sign-in. */
	const TArray<FString>& GetMapPool() const { return MapPool; }
	const FString& GetSelectedMap() const { return SelectedMap; }
	void SetSelectedMap(const FString& MapPath);
	/** "Any map" for an empty path, else the map's name with spaces ("/Game/Maps/SmallHouse" -> "Small House"). */
	static FString MapDisplayName(const FString& MapPath);

	// ---- Actions (sent to the service; it answers with new state or an error notice).
	void InviteToParty(const FString& Name);
	void RespondToInvite(const FString& InviteId, bool bAccept);
	void LeaveParty();
	void KickFromParty(const FString& PlayerId);
	/** Searches for Mode on the selected map (GetSelectedMap). */
	void JoinQueue(const FString& Mode);
	void LeaveQueue();

	/** Runs one dev command ("invite Bravo", "accept", "queue opens", "cancel", "leave", "kick Bravo"). */
	void RunCommand(const FString& Command);

private:
	void Connect();
	void CloseSocket();
	void Send(const TSharedRef<FJsonObject>& Message);
	void OnMessage(const FString& Text);
	void ReadParty(const FJsonObject& Msg);
	void OnMatch(const FJsonObject& Msg);
	bool Tick(float DeltaTime);
	void Changed() { ++Revision; }

	TSharedPtr<IWebSocket> Socket;
	FTSTicker::FDelegateHandle TickHandle;
	ELobbyConnection Connection = ELobbyConnection::Offline;
	FString LobbyUrl;
	FString Name;
	FString StatusText;
	/** Signed in: reconnect when the socket drops. */
	bool bWantOnline = false;
	double ReconnectAt = 0.0;
	/** -LobbyAuto commands still to run after signing in. */
	TArray<FString> PendingAuto;
	double NextAutoAt = 0.0;

	FLobbyPlayer Me;
	FLobbyParty Party;
	TArray<FString> MapPool;
	FString SelectedMap;
	TArray<FLobbyInvite> Invites;
	TArray<FLobbyNotice> Notices;
	int32 Revision = 0;
};
