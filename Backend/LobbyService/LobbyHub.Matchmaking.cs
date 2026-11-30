using System.Security.Cryptography;
using System.Text.Json.Nodes;

namespace SquadLobby;

/// <summary>Queues, match forming (GDD §3.4.1) and dedicated servers (§14.5).</summary>
public sealed partial class LobbyHub
{
    // ---------------------------------------------------------------- Queue

    void JoinQueue(Player p, string mode, string map)
    {
        if (map is "any" or "Any") map = "";
        Require(map.Length == 0 || _opt.Maps.Contains(map), $"Unknown map '{map}'.");
        var party = PartyOf(p);
        Require(party.LeaderId == p.Id, "Only the party leader can start the search.");
        Require(party.Queue == null, "Your party is already searching.");
        Require(mode != Modes.Regiment, "Regiment battles arrive with regiments.");
        Require(mode is Modes.Opens or Modes.Ranked, $"Unknown mode '{mode}'.");
        Require(party.Members.All(id => !_players.TryGetValue(id, out var m) || m.MatchId == null), "Someone in your party is still in a match.");
        if (mode == Modes.Ranked)
        {
            Require(party.Members.Count <= _opt.RankedMaxParty, $"Ranked parties hold up to {_opt.RankedMaxParty} players.");
        }
        else
        {
            Require(party.Members.Count <= _opt.OpensMaxPerSide, $"Opens parties hold up to {_opt.OpensMaxPerSide} players.");
        }
        party.Queue = new QueueEntry { Mode = mode, Map = map, Since = DateTime.UtcNow };
        log.LogInformation("{Name}'s party ({Count}) queues for {Mode} on {Map}", p.Name, party.Members.Count, mode, map.Length == 0 ? "any map" : map);
        SendParty(party);
    }

    void LeaveQueue(Player p)
    {
        var party = PartyOf(p);
        Require(party.LeaderId == p.Id, "Only the party leader can cancel the search.");
        Require(party.Queue != null, "Your party is not searching.");
        CancelQueue(party, $"{p.Name} cancelled the search.");
    }

    /// <summary>Takes the party out of the queue. If it was already in a forming match, that match is called off and the other parties go back to the queue.</summary>
    void CancelQueue(Party party, string reason)
    {
        var queue = party.Queue;
        if (queue == null) return;
        party.Queue = null;
        if (queue.MatchId != null)
        {
            var server = _servers.Values.FirstOrDefault(s => s.Assignment?.MatchId == queue.MatchId);
            if (server != null) CallOffMatch(server, $"Match cancelled: {reason}");
        }
        foreach (var id in party.Members)
        {
            if (_players.TryGetValue(id, out var m)) m.Conn.Send(Notice($"Search stopped: {reason}", "warn"));
        }
        SendParty(party);
    }

    /// <summary>A forming match fell through: the server is freed and its parties go back to the queue where they were.</summary>
    void CallOffMatch(GameServer server, string reason)
    {
        var a = server.Assignment;
        if (a == null) return;
        server.Assignment = null;
        log.LogWarning("Match {Match} on {Server} called off: {Reason}", a.MatchId, server.Endpoint, reason);
        foreach (var partyId in a.Players.Select(x => x.PartyId).Distinct())
        {
            if (!_parties.TryGetValue(partyId, out var party) || party.Queue?.MatchId != a.MatchId) continue;
            party.Queue.MatchId = null;
            foreach (var id in party.Members)
            {
                if (_players.TryGetValue(id, out var m)) m.Conn.Send(Notice($"{reason} Back in the queue.", "warn"));
            }
            SendParty(party);
        }
    }

    // ---------------------------------------------------------------- Matchmaker tick (once a second)

    public void Tick()
    {
        lock (_gate)
        {
            var now = DateTime.UtcNow;
            foreach (var inv in _invites.Values.Where(i => i.Expires <= now).ToList())
            {
                RemoveInvite(inv, notifyTarget: true);
            }
            foreach (var server in _servers.Values.ToList())
            {
                if ((now - server.LastSeen).TotalSeconds > _opt.ServerTimeoutSeconds)
                {
                    log.LogWarning("Server {Server} stopped answering", server.Endpoint);
                    _servers.Remove(server.Id);
                    if (server.Assignment is { Ready: false }) CallOffMatch(server, "The server stopped answering.");
                    else if (server.Assignment != null) FinishMatch(server.Assignment.MatchId);
                }
                else if (server.Assignment is { Ready: false } a && (now - a.Created).TotalSeconds > _opt.ServerReadySeconds)
                {
                    CallOffMatch(server, "The server didn't start in time.");
                }
            }
            FormMatches(Modes.Opens, now);
            FormMatches(Modes.Ranked, now);
        }
    }

    void FormMatches(string mode, DateTime now)
    {
        while (true)
        {
            var queued = _parties.Values.Where(p => p.Queue is { MatchId: null } q && q.Mode == mode).OrderBy(p => p.Queue!.Since).ToList();
            if (queued.Count == 0) return;
            if (FormWithMaps(mode, queued, now) is not var (sideA, sideB, map))
            {
                SetWaitingForServer(queued, false);
                return;
            }
            var server = _servers.Values.FirstOrDefault(s => s.Assignment == null && (_opt.BuildId.Length == 0 || s.Build == _opt.BuildId));
            if (server == null)
            {
                SetWaitingForServer(sideA.Concat(sideB), true);
                return;
            }
            Assign(server, mode, sideA, sideB, map, now);
        }
    }

    /// <summary>
    /// Map preferences (GDD §3.4.1): parties that asked for a map are matched only with parties that asked for the same
    /// map or for any map. Each asked-for map is tried in the order its longest-waiting party joined, then the parties
    /// that take any map on their own (a random map from the pool).
    /// </summary>
    (List<Party>, List<Party>, string)? FormWithMaps(string mode, List<Party> queued, DateTime now)
    {
        var asked = queued.Where(p => p.Queue!.Map.Length > 0).Select(p => p.Queue!.Map).Distinct().ToList();
        foreach (var map in asked)
        {
            var candidates = queued.Where(p => p.Queue!.Map.Length == 0 || p.Queue.Map == map).ToList();
            var formed = mode == Modes.Ranked ? FormRanked(candidates, now) : FormOpens(candidates, now);
            if (formed is var (a, b)) return (a, b, map);
        }
        var anyMap = queued.Where(p => p.Queue!.Map.Length == 0).ToList();
        if (anyMap.Count > 0)
        {
            var formed = mode == Modes.Ranked ? FormRanked(anyMap, now) : FormOpens(anyMap, now);
            if (formed is var (a, b))
            {
                return (a, b, _opt.Maps.Length > 0 ? _opt.Maps[Random.Shared.Next(_opt.Maps.Length)] : "/Game/Maps/Farmstead");
            }
        }
        return null;
    }

    void SetWaitingForServer(IEnumerable<Party> parties, bool waiting)
    {
        foreach (var party in parties)
        {
            if (party.Queue == null || party.Queue.WaitingForServer == waiting) continue;
            party.Queue.WaitingForServer = waiting;
            SendParty(party);
        }
    }

    /// <summary>
    /// Opens: fill both sides to the target (or the largest party), oldest parties first on the smaller side; after the
    /// fill time, start with what there is if each side has the minimum.
    /// </summary>
    (List<Party>, List<Party>)? FormOpens(List<Party> queued, DateTime now)
    {
        var perSide = Math.Min(_opt.OpensMaxPerSide, Math.Max(_opt.OpensTargetPerSide, queued.Max(p => p.Members.Count)));
        var (a, b) = Pack(queued, perSide);
        int na = a.Sum(p => p.Members.Count), nb = b.Sum(p => p.Members.Count);
        if (na == perSide && nb == perSide) return (a, b);
        var waited = (now - queued[0].Queue!.Since).TotalSeconds;
        if (waited >= _opt.OpensFillSeconds && na >= _opt.OpensMinPerSide && nb >= _opt.OpensMinPerSide) return (a, b);
        return null;
    }

    /// <summary>Ranked: exactly N v N among parties whose average ELO is near the longest-waiting party's (the window widens with its wait).</summary>
    (List<Party>, List<Party>)? FormRanked(List<Party> queued, DateTime now)
    {
        var anchor = queued[0];
        var waited = (now - anchor.Queue!.Since).TotalSeconds;
        var window = _opt.RankedEloWindow + _opt.RankedEloWidenPer30s * (int)(waited / 30);
        var anchorElo = AverageElo(anchor);
        var candidates = queued.Where(p => Math.Abs(AverageElo(p) - anchorElo) <= window).ToList();
        var (a, b) = Pack(candidates, _opt.RankedPerSide);
        if (a.Sum(p => p.Members.Count) == _opt.RankedPerSide && b.Sum(p => p.Members.Count) == _opt.RankedPerSide && a.Concat(b).Contains(anchor))
        {
            return (a, b);
        }
        return null;
    }

    double AverageElo(Party party) => party.Members.Select(id => _players.TryGetValue(id, out var m) ? m.Profile.Elo : 100).DefaultIfEmpty(100).Average();

    /// <summary>Places parties (in order) whole on the side with fewer players, skipping any that don't fit.</summary>
    static (List<Party>, List<Party>) Pack(List<Party> parties, int perSide)
    {
        List<Party> a = [], b = [];
        int na = 0, nb = 0;
        foreach (var party in parties)
        {
            var n = party.Members.Count;
            var first = na <= nb;
            if (first && na + n <= perSide) { a.Add(party); na += n; }
            else if (!first && nb + n <= perSide) { b.Add(party); nb += n; }
            else if (na + n <= perSide) { a.Add(party); na += n; }
            else if (nb + n <= perSide) { b.Add(party); nb += n; }
            if (na == perSide && nb == perSide) break;
        }
        return (a, b);
    }

    void Assign(GameServer server, string mode, List<Party> sideA, List<Party> sideB, string map, DateTime now)
    {
        var a = new Assignment { MatchId = NewId(8), Mode = mode, Map = map, Created = now };
        for (var team = 0; team < 2; team++)
        {
            foreach (var party in team == 0 ? sideA : sideB)
            {
                foreach (var id in party.Members)
                {
                    if (!_players.TryGetValue(id, out var m)) continue;
                    a.Players.Add(new AssignedPlayer { PlayerId = m.Id, Name = m.Name, PartyId = party.Id, Team = team, Ticket = NewId(16) });
                }
                party.Queue!.MatchId = a.MatchId;
                party.Queue.WaitingForServer = false;
            }
        }
        server.Assignment = a;
        log.LogInformation("Match {Match} ({Mode}, {Map}) on {Server}: {A} v {B}", a.MatchId, mode, map, server.Endpoint,
            string.Join(",", a.Players.Where(x => x.Team == 0).Select(x => x.Name)), string.Join(",", a.Players.Where(x => x.Team == 1).Select(x => x.Name)));
        foreach (var party in sideA.Concat(sideB)) SendParty(party);
    }

    // ---------------------------------------------------------------- Dedicated servers (HTTP, see Program.cs)

    public bool CheckServerKey(string? key) => string.Equals(key, _opt.ServerKey, StringComparison.Ordinal);

    public JsonObject RegisterServer(string address, int port, string build)
    {
        lock (_gate)
        {
            // A server restarting on the same port replaces its old entry.
            foreach (var old in _servers.Values.Where(s => s.Address == address && s.Port == port).ToList())
            {
                _servers.Remove(old.Id);
                if (old.Assignment is { Ready: false }) CallOffMatch(old, "The server restarted.");
                else if (old.Assignment != null) FinishMatch(old.Assignment.MatchId);
            }
            var server = new GameServer { Id = NewId(), Address = address, Port = port, Build = build, LastSeen = DateTime.UtcNow };
            _servers[server.Id] = server;
            log.LogInformation("Server {Server} registered (build '{Build}')", server.Endpoint, build);
            return new JsonObject { ["server"] = server.Id };
        }
    }

    /// <summary>Heartbeat: null if the server is unknown (it should register again); otherwise its assignment, if any.</summary>
    public JsonObject? Heartbeat(string serverId)
    {
        lock (_gate)
        {
            if (!_servers.TryGetValue(serverId, out var server)) return null;
            server.LastSeen = DateTime.UtcNow;
            return new JsonObject { ["assignment"] = server.Assignment == null ? null : AssignmentJson(server.Assignment) };
        }
    }

    static JsonObject AssignmentJson(Assignment a) => new()
    {
        ["match"] = a.MatchId,
        ["mode"] = a.Mode,
        ["map"] = a.Map,
        ["perSide"] = a.PerSide,
        ["players"] = new JsonArray(a.Players.Select(p => (JsonNode)new JsonObject
        {
            ["id"] = p.PlayerId,
            ["name"] = p.Name,
            ["team"] = p.Team,
            ["ticket"] = p.Ticket,
        }).ToArray()),
    };

    /// <summary>The server has loaded the map for the match: send its players there.</summary>
    public bool ServerReady(string serverId, string matchId)
    {
        lock (_gate)
        {
            if (!_servers.TryGetValue(serverId, out var server) || server.Assignment?.MatchId != matchId) return false;
            var a = server.Assignment;
            if (a.Ready) return true;
            a.Ready = true;
            log.LogInformation("Match {Match} ready on {Server}", matchId, server.Endpoint);
            var parties = new HashSet<string>();
            foreach (var ap in a.Players)
            {
                parties.Add(ap.PartyId);
                if (!_players.TryGetValue(ap.PlayerId, out var m)) continue;
                m.MatchId = a.MatchId;
                m.Conn.Send(Msg("match", new()
                {
                    ["match"] = a.MatchId,
                    ["mode"] = a.Mode,
                    ["map"] = a.Map,
                    ["address"] = server.Endpoint,
                    ["ticket"] = ap.Ticket,
                    ["team"] = ap.Team,
                }));
            }
            foreach (var id in parties)
            {
                if (!_parties.TryGetValue(id, out var party)) continue;
                if (party.Queue?.MatchId == a.MatchId) party.Queue = null;
                SendParty(party);
            }
            return true;
        }
    }

    /// <summary>The match is over (or its server went away): the server is free and its players are back in the lobby.</summary>
    public bool ServerFinished(string serverId, string matchId)
    {
        lock (_gate)
        {
            if (!_servers.TryGetValue(serverId, out var server) || server.Assignment?.MatchId != matchId) return false;
            server.Assignment = null;
            FinishMatch(matchId);
            log.LogInformation("Match {Match} finished on {Server}", matchId, server.Endpoint);
            return true;
        }
    }

    void FinishMatch(string matchId)
    {
        var touched = new HashSet<string>();
        foreach (var p in _players.Values.Where(p => p.MatchId == matchId))
        {
            p.MatchId = null;
            touched.Add(p.PartyId);
        }
        foreach (var id in touched)
        {
            if (_parties.TryGetValue(id, out var party)) SendParty(party);
        }
    }
}
