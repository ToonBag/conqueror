using System.Net.WebSockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Microsoft.Extensions.Options;

namespace SquadLobby;

/// <summary>
/// All lobby state (GDD §3, §14.5): online players, parties, invites, queues and game servers. Every change happens
/// under one lock (<see cref="_gate"/>), so handlers stay simple; sending only queues text on each connection.
/// Protocol: PROTOCOL.md. Matchmaking and servers: LobbyHub.Matchmaking.cs.
/// </summary>
public sealed partial class LobbyHub(IOptions<LobbyOptions> options, ProfileStore profiles, ILogger<LobbyHub> log)
{
    readonly object _gate = new();
    readonly LobbyOptions _opt = options.Value;
    readonly Dictionary<string, Player> _players = [];
    readonly Dictionary<string, Party> _parties = [];
    readonly Dictionary<string, Invite> _invites = [];
    readonly Dictionary<string, GameServer> _servers = [];

    [GeneratedRegex(@"^[A-Za-z0-9_\-]{3,20}$")]
    private static partial Regex NameRegex();

    static string NewId(int bytes = 6) => Convert.ToHexString(RandomNumberGenerator.GetBytes(bytes)).ToLowerInvariant();

    // ---------------------------------------------------------------- Client sessions

    public async Task RunClientAsync(WebSocket socket, string name, string build, CancellationToken ct)
    {
        var conn = new ClientConnection(socket);
        using var cts = CancellationTokenSource.CreateLinkedTokenSource(ct);
        var pump = conn.PumpAsync(cts.Token);

        name = name.Trim();
        string? refusal = null;
        if (!NameRegex().IsMatch(name)) refusal = "Names are 3 to 20 letters, digits, - or _.";
        else if (_opt.BuildId.Length > 0 && build != _opt.BuildId) refusal = $"Your game is a different build from the lobby (yours: {(build.Length > 0 ? build : "unknown")}, lobby: {_opt.BuildId}). Update the game.";
        if (refusal != null)
        {
            conn.Send(Msg("refused", new() { ["reason"] = refusal }));
            conn.Complete();
            await pump;
            return;
        }

        Player player;
        lock (_gate) player = Login(name, conn);
        try
        {
            await ReadLoopAsync(socket, player, conn, cts.Token);
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException) { }
        finally
        {
            lock (_gate) Logout(player, conn);
            conn.Complete();
            try { await pump.WaitAsync(TimeSpan.FromSeconds(2)); } catch { }
            cts.Cancel();
        }
    }

    async Task ReadLoopAsync(WebSocket socket, Player player, ClientConnection conn, CancellationToken ct)
    {
        var buffer = new byte[16 * 1024];
        var message = new MemoryStream();
        while (socket.State == WebSocketState.Open)
        {
            var result = await socket.ReceiveAsync(buffer, ct);
            if (result.MessageType == WebSocketMessageType.Close) break;
            message.Write(buffer, 0, result.Count);
            if (message.Length > 64 * 1024) break; // Nothing legitimate is this big.
            if (!result.EndOfMessage) continue;
            var text = Encoding.UTF8.GetString(message.GetBuffer(), 0, (int)message.Length);
            message.SetLength(0);
            JsonObject? msg;
            try { msg = JsonNode.Parse(text) as JsonObject; }
            catch (JsonException) { msg = null; }
            if (msg == null) continue;
            lock (_gate)
            {
                if (player.Conn != conn) break; // Signed in elsewhere.
                Handle(player, msg);
            }
        }
    }

    Player Login(string name, ClientConnection conn)
    {
        var profile = profiles.GetOrCreate(name);
        if (_players.TryGetValue(profile.Id, out var player))
        {
            // Same name signed in again (e.g. the game restarted before the old socket timed out): the new one wins.
            player.Conn.Send(Notice("You signed in from somewhere else.", "warn"));
            player.Conn.Kick();
            player.Conn = conn;
        }
        else
        {
            player = new Player(profile, conn);
            _players[player.Id] = player;
            CreateSoloParty(player);
        }
        log.LogInformation("{Name} signed in ({Count} online)", player.Name, _players.Count);
        conn.Send(Msg("welcome", new() { ["you"] = PlayerJson(player), ["maps"] = new JsonArray(_opt.Maps.Select(m => (JsonNode)m).ToArray()) }));
        SendParty(_parties[player.PartyId]);
        foreach (var inv in _invites.Values.Where(i => i.ToId == player.Id))
        {
            conn.Send(InviteJson(inv));
        }
        return player;
    }

    void Logout(Player player, ClientConnection conn)
    {
        if (player.Conn != conn) return; // Replaced by a newer sign-in.
        _players.Remove(player.Id);
        foreach (var inv in _invites.Values.Where(i => i.ToId == player.Id || i.FromId == player.Id).ToList())
        {
            RemoveInvite(inv, notifyTarget: true);
        }
        if (_parties.TryGetValue(player.PartyId, out var party))
        {
            LeaveParty(player, party, $"{player.Name} went offline.");
        }
        log.LogInformation("{Name} signed out ({Count} online)", player.Name, _players.Count);
    }

    void Handle(Player p, JsonObject msg)
    {
        var type = (string?)msg["t"] ?? "";
        try
        {
            switch (type)
            {
                case "party.invite": InviteToParty(p, (string?)msg["name"] ?? ""); break;
                case "party.respond": RespondToInvite(p, (string?)msg["invite"] ?? "", (bool?)msg["accept"] ?? false); break;
                case "party.leave": LeaveToSolo(p); break;
                case "party.kick": Kick(p, (string?)msg["player"] ?? ""); break;
                case "queue.join": JoinQueue(p, (string?)msg["mode"] ?? "", (string?)msg["map"] ?? ""); break;
                case "queue.leave": LeaveQueue(p); break;
                case "ping": p.Conn.Send(Msg("pong")); break;
                default: p.Conn.Send(Error($"Unknown message '{type}'.")); break;
            }
        }
        catch (InvalidOperationException e)
        {
            // Thrown by Require(): the player's own mistake, reported back to them.
            p.Conn.Send(Error(e.Message));
        }
    }

    static void Require(bool condition, string message)
    {
        if (!condition) throw new InvalidOperationException(message);
    }

    // ---------------------------------------------------------------- Parties (GDD §3.4)

    Party CreateSoloParty(Player player)
    {
        var party = new Party { Id = NewId(), LeaderId = player.Id };
        party.Members.Add(player.Id);
        _parties[party.Id] = party;
        player.PartyId = party.Id;
        return party;
    }

    Party PartyOf(Player p) => _parties[p.PartyId];

    /// <summary>Takes the player out of the party. The leader going disbands it: every other member leads a party of one.</summary>
    void LeaveParty(Player player, Party party, string reason)
    {
        CancelQueue(party, reason);
        party.Members.Remove(player.Id);
        if (party.LeaderId == player.Id)
        {
            _parties.Remove(party.Id);
            foreach (var inv in _invites.Values.Where(i => i.PartyId == party.Id).ToList())
            {
                RemoveInvite(inv, notifyTarget: true);
            }
            foreach (var id in party.Members)
            {
                if (!_players.TryGetValue(id, out var member)) continue;
                var solo = CreateSoloParty(member);
                member.Conn.Send(Notice($"The party was disbanded: {player.Name} (the leader) left.", "warn"));
                SendParty(solo);
            }
            party.Members.Clear();
        }
        else
        {
            SendParty(party);
        }
    }

    void LeaveToSolo(Player p)
    {
        var party = PartyOf(p);
        Require(party.Members.Count > 1, "You are not in a party with anyone.");
        LeaveParty(p, party, $"{p.Name} left the party.");
        SendParty(CreateSoloParty(p));
    }

    void Kick(Player leader, string targetId)
    {
        var party = PartyOf(leader);
        Require(party.LeaderId == leader.Id, "Only the party leader can kick.");
        Require(targetId != leader.Id && party.Members.Contains(targetId) && _players.ContainsKey(targetId), "That player is not in your party.");
        var target = _players[targetId];
        LeaveParty(target, party, $"{target.Name} was removed from the party.");
        target.Conn.Send(Notice("You were removed from the party.", "warn"));
        SendParty(CreateSoloParty(target));
    }

    void InviteToParty(Player from, string name)
    {
        var party = PartyOf(from);
        Require(party.LeaderId == from.Id, "Only the party leader can invite.");
        var target = _players.Values.FirstOrDefault(x => string.Equals(x.Name, name.Trim(), StringComparison.OrdinalIgnoreCase));
        Require(target != null, $"No player called '{name}' is online.");
        Require(target!.Id != from.Id, "You can't invite yourself.");
        Require(!party.Members.Contains(target.Id), $"{target.Name} is already in your party.");
        Require(party.Members.Count < _opt.MaxPartySize, $"The party is full ({_opt.MaxPartySize}).");
        var existing = _invites.Values.FirstOrDefault(i => i.PartyId == party.Id && i.ToId == target.Id);
        if (existing != null)
        {
            existing.Expires = DateTime.UtcNow.AddSeconds(_opt.InviteSeconds);
            target.Conn.Send(InviteJson(existing));
        }
        else
        {
            var inv = new Invite { Id = NewId(), PartyId = party.Id, FromId = from.Id, ToId = target.Id, Expires = DateTime.UtcNow.AddSeconds(_opt.InviteSeconds) };
            _invites[inv.Id] = inv;
            target.Conn.Send(InviteJson(inv));
        }
        from.Conn.Send(Notice($"Invited {target.Name}."));
    }

    void RespondToInvite(Player p, string inviteId, bool accept)
    {
        Require(_invites.TryGetValue(inviteId, out var inv) && inv.ToId == p.Id, "That invite has expired.");
        RemoveInvite(inv!, notifyTarget: true);
        _players.TryGetValue(inv!.FromId, out var from);
        if (!accept)
        {
            from?.Conn.Send(Notice($"{p.Name} declined your invite."));
            return;
        }
        Require(_parties.TryGetValue(inv.PartyId, out var party), "That party no longer exists.");
        Require(party!.Members.Count < _opt.MaxPartySize, "That party is full.");
        var current = PartyOf(p);
        Require(current.Id != party.Id, "You are already in that party.");
        LeaveParty(p, current, $"{p.Name} joined another party.");
        CancelQueue(party, $"{p.Name} joined the party.");
        party.Members.Add(p.Id);
        p.PartyId = party.Id;
        SendParty(party);
    }

    void RemoveInvite(Invite inv, bool notifyTarget)
    {
        _invites.Remove(inv.Id);
        if (notifyTarget && _players.TryGetValue(inv.ToId, out var to))
        {
            to.Conn.Send(Msg("invite.gone", new() { ["invite"] = inv.Id }));
        }
    }

    // ---------------------------------------------------------------- Messages

    static JsonObject Msg(string type, JsonObject? body = null)
    {
        var o = body ?? [];
        o["t"] = type;
        return o;
    }

    static JsonObject Notice(string text, string level = "info") => Msg("notice", new() { ["text"] = text, ["level"] = level });
    static JsonObject Error(string text) => Notice(text, "error");

    string StatusOf(Player p)
    {
        if (p.MatchId != null) return "In match";
        return _parties.TryGetValue(p.PartyId, out var party) && party.Queue != null ? "In queue" : "In lobby";
    }

    JsonObject PlayerJson(Player p) => new()
    {
        ["id"] = p.Id,
        ["name"] = p.Name,
        ["elo"] = p.Profile.Elo,
        ["rank"] = Ranks.ForElo(p.Profile.Elo),
        ["status"] = StatusOf(p),
    };

    JsonObject InviteJson(Invite inv)
    {
        _players.TryGetValue(inv.FromId, out var from);
        _parties.TryGetValue(inv.PartyId, out var party);
        return Msg("invite", new()
        {
            ["invite"] = inv.Id,
            ["from"] = from?.Name ?? "?",
            ["size"] = party?.Members.Count ?? 1,
            ["seconds"] = Math.Max(0, (int)(inv.Expires - DateTime.UtcNow).TotalSeconds),
        });
    }

    string QueueState(QueueEntry q) => q.MatchId != null ? "found" : q.WaitingForServer ? "waiting_server" : "searching";

    /// <summary>Sends the party (members, leader, queue) to every member.</summary>
    void SendParty(Party party)
    {
        var members = new JsonArray();
        foreach (var id in party.Members)
        {
            if (_players.TryGetValue(id, out var m)) members.Add(PlayerJson(m));
        }
        JsonNode? queue = party.Queue == null ? null : new JsonObject
        {
            ["mode"] = party.Queue.Mode,
            ["map"] = party.Queue.Map,
            ["seconds"] = (int)(DateTime.UtcNow - party.Queue.Since).TotalSeconds,
            ["state"] = QueueState(party.Queue),
        };
        foreach (var id in party.Members)
        {
            if (!_players.TryGetValue(id, out var m)) continue;
            m.Conn.Send(Msg("party", new()
            {
                ["id"] = party.Id,
                ["leader"] = party.LeaderId,
                ["max"] = _opt.MaxPartySize,
                ["members"] = members.DeepClone(),
                ["queue"] = queue?.DeepClone(),
            }));
        }
    }

    // ---------------------------------------------------------------- Debug

    /// <summary>GET /state: everything, for tests and debugging.</summary>
    public JsonObject DebugState()
    {
        lock (_gate)
        {
            var parties = new JsonArray();
            foreach (var party in _parties.Values)
            {
                parties.Add(new JsonObject
                {
                    ["id"] = party.Id,
                    ["leader"] = _players.TryGetValue(party.LeaderId, out var l) ? l.Name : party.LeaderId,
                    ["members"] = new JsonArray(party.Members.Select(id => (JsonNode)(_players.TryGetValue(id, out var m) ? m.Name : id)).ToArray()),
                    ["queue"] = party.Queue == null ? null : $"{party.Queue.Mode}:{QueueState(party.Queue)}",
                });
            }
            var servers = new JsonArray();
            foreach (var s in _servers.Values)
            {
                servers.Add(new JsonObject
                {
                    ["id"] = s.Id,
                    ["endpoint"] = s.Endpoint,
                    ["match"] = s.Assignment?.MatchId,
                    ["ready"] = s.Assignment?.Ready,
                    ["players"] = s.Assignment == null ? null : new JsonArray(s.Assignment.Players.Select(p => (JsonNode)$"{p.Name}:{p.Team}").ToArray()),
                });
            }
            return new JsonObject
            {
                ["online"] = new JsonArray(_players.Values.Select(p => (JsonNode)$"{p.Name}:{StatusOf(p)}").ToArray()),
                ["parties"] = parties,
                ["invites"] = _invites.Count,
                ["servers"] = servers,
            };
        }
    }
}
