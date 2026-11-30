using System.Net.WebSockets;
using System.Text;
using System.Text.Json.Nodes;
using System.Threading.Channels;

namespace SquadLobby;

/// <summary>Tuning, from appsettings.json "Lobby" (GDD §3.4, §3.4.1). Override any of them on the command line, e.g. --Lobby:OpensMinPerSide=1.</summary>
public sealed class LobbyOptions
{
    public string DataDir { get; set; } = "data";
    /// <summary>Dedicated servers send it as X-Server-Key.</summary>
    public string ServerKey { get; set; } = "dev";
    /// <summary>Non-empty: clients and servers of other builds are refused.</summary>
    public string BuildId { get; set; } = "";
    public int MaxPartySize { get; set; } = 32;
    public int InviteSeconds { get; set; } = 60;
    public int OpensMinPerSide { get; set; } = 2;
    public int OpensTargetPerSide { get; set; } = 5;
    public int OpensMaxPerSide { get; set; } = 32;
    public int OpensFillSeconds { get; set; } = 60;
    public int RankedPerSide { get; set; } = 5;
    public int RankedMaxParty { get; set; } = 5;
    public int RankedEloWindow { get; set; } = 100;
    public int RankedEloWidenPer30s { get; set; } = 50;
    public int ServerReadySeconds { get; set; } = 60;
    public int ServerTimeoutSeconds { get; set; } = 10;
    /// <summary>
    /// The map pool (appsettings.json). Empty by default: configuration binding appends to an array's initial
    /// items, so a default here was listed twice. With no maps configured, matches use Farmstead.
    /// </summary>
    public string[] Maps { get; set; } = [];
}

/// <summary>Player rank from ELO (GDD §12.1).</summary>
public static class Ranks
{
    static readonly (int Max, string Name)[] Ladder =
    [
        (100, "Private"), (200, "Private First Class"), (300, "Corporal"), (400, "Sergeant"), (500, "Staff Sergeant"),
        (600, "Platoon Sergeant"), (700, "Master Sergeant"), (800, "First Sergeant"), (1000, "Sergeant Major"),
        (1500, "Warrant Officer (W-1)"), (2000, "Warrant Officer (W-2)"), (2500, "Warrant Officer (W-3)"),
    ];

    public static string ForElo(int elo)
    {
        foreach (var (max, name) in Ladder)
        {
            if (elo <= max) return name;
        }
        return "Chief Warrant Officer";
    }
}

public static class Modes
{
    public const string Opens = "opens";
    public const string Ranked = "ranked";
    public const string Regiment = "regiment";
}

/// <summary>An online player. Exists only while their WebSocket is open; the persistent part is the Profile.</summary>
public sealed class Player(Profile profile, ClientConnection conn)
{
    public Profile Profile { get; } = profile;
    public string Id => Profile.Id;
    public string Name => Profile.Name;
    public ClientConnection Conn { get; set; } = conn;
    public string PartyId { get; set; } = "";
    /// <summary>The match the player was sent to, until its server reports it finished.</summary>
    public string? MatchId { get; set; }
}

public sealed class QueueEntry
{
    public required string Mode { get; init; }
    /// <summary>The map the party asked for (a path from LobbyOptions.Maps), or "" for any map.</summary>
    public string Map { get; init; } = "";
    public DateTime Since { get; init; }
    /// <summary>Formed into a match that a server is loading.</summary>
    public string? MatchId { get; set; }
    /// <summary>A match could form but no server is free.</summary>
    public bool WaitingForServer { get; set; }
}

public sealed class Party
{
    public required string Id { get; init; }
    public required string LeaderId { get; set; }
    public List<string> Members { get; } = [];
    public QueueEntry? Queue { get; set; }
}

public sealed class Invite
{
    public required string Id { get; init; }
    public required string PartyId { get; init; }
    public required string FromId { get; init; }
    public required string ToId { get; init; }
    public DateTime Expires { get; set; }
}

public sealed class AssignedPlayer
{
    public required string PlayerId { get; init; }
    public required string Name { get; init; }
    public required string PartyId { get; init; }
    /// <summary>0 or 1; the server maps it to Allies / Axis.</summary>
    public int Team { get; init; }
    public required string Ticket { get; init; }
}

public sealed class Assignment
{
    public required string MatchId { get; init; }
    public required string Mode { get; init; }
    public required string Map { get; init; }
    public List<AssignedPlayer> Players { get; } = [];
    public DateTime Created { get; init; }
    public bool Ready { get; set; }

    public int PerSide => Math.Max(Players.Count(p => p.Team == 0), Players.Count(p => p.Team == 1));
}

public sealed class GameServer
{
    public required string Id { get; init; }
    public required string Address { get; init; }
    public int Port { get; init; }
    public string Build { get; init; } = "";
    public DateTime LastSeen { get; set; }
    public Assignment? Assignment { get; set; }
    public string Endpoint => $"{Address}:{Port}";
}

/// <summary>One client's WebSocket: everything sent goes through a queue drained by one writer task.</summary>
public sealed class ClientConnection(WebSocket socket)
{
    readonly Channel<string> _outbox = Channel.CreateUnbounded<string>(new UnboundedChannelOptions { SingleReader = true });
    public WebSocket Socket { get; } = socket;

    public void Send(JsonObject message) => _outbox.Writer.TryWrite(message.ToJsonString());

    /// <summary>Signed in elsewhere: send what's queued, then drop the socket.</summary>
    public void Kick() => _outbox.Writer.TryComplete();

    public async Task PumpAsync(CancellationToken ct)
    {
        try
        {
            await foreach (var text in _outbox.Reader.ReadAllAsync(ct))
            {
                await Socket.SendAsync(Encoding.UTF8.GetBytes(text), WebSocketMessageType.Text, true, ct);
            }
            // Completed by Kick or logout.
            if (Socket.State == WebSocketState.Open)
            {
                await Socket.CloseOutputAsync(WebSocketCloseStatus.NormalClosure, "bye", ct);
            }
        }
        catch (OperationCanceledException) { }
        catch (WebSocketException) { }
        finally
        {
            if (Socket.State != WebSocketState.Closed && Socket.State != WebSocketState.Aborted && !ct.IsCancellationRequested)
            {
                Socket.Abort();
            }
        }
    }

    public void Complete() => _outbox.Writer.TryComplete();
}
