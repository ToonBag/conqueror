# Lobby service protocol (GDD §14.5)

Run: `dotnet run --project Backend/LobbyService` (listens on `http://127.0.0.1:7350`; `--Urls=...` or `PORT` to change).
Settings: `appsettings.json` → `Lobby`, overridable as `--Lobby:OpensMinPerSide=1`. Profiles: `<DataDir>/profiles.json`.
Test: start it with `--Lobby:OpensMinPerSide=1 --Lobby:OpensFillSeconds=2 --Urls=http://127.0.0.1:7351`, then `node Backend/LobbyService/Tests/lobby_test.mjs`.

## Clients: WebSocket `/ws?name=<name>&build=<build id>`

Every message is one JSON object with a type `t`. Sign-in is by name (development only; Steam auth later).
Signing in again with the same name replaces the older connection.

### Client → service

| `t` | Fields | |
| --- | --- | --- |
| `party.invite` | `name` | Leader only. |
| `party.respond` | `invite`, `accept` (bool) | Accepting leaves your current party. |
| `party.leave` | | Leader leaving disbands the party. |
| `party.kick` | `player` (id) | Leader only. |
| `queue.join` | `mode`: `opens` / `ranked`, `map`: a map path from `welcome.maps`, or `""` / `any` | Leader only. `regiment` is refused until M3. Parties are matched only with parties asking for the same map or any map (GDD §3.4.1). |
| `queue.leave` | | Leader only. |
| `ping` | | Answered with `pong`. |

### Service → client

| `t` | Fields |
| --- | --- |
| `welcome` | `you`: player, `maps`: the map pool (map paths, from `Lobby:Maps`) |
| `refused` | `reason` (bad name or build; the socket then closes) |
| `party` | `id`, `leader` (player id), `max`, `members`: [player], `queue`: null or `{mode, map, seconds, state}` (`map` `""` = any) with state `searching` / `waiting_server` / `found` |
| `invite` | `invite` (id), `from` (name), `size`, `seconds` (until it lapses) |
| `invite.gone` | `invite` |
| `match` | `match`, `mode`, `map`, `address` (`host:port`), `ticket`, `team` (0/1). Connect with `open <address>?Ticket=<ticket>` |
| `notice` | `text`, `level`: `info` / `warn` / `error` |

A player is `{id, name, elo, rank, status}`, status `In lobby` / `In queue` / `In match`.

## Dedicated servers: HTTP, header `X-Server-Key: <Lobby:ServerKey>`

| Call | Body | Reply |
| --- | --- | --- |
| `POST /servers/register` | `{port, build, address?}` | `{server}` (address defaults to the caller's IP) |
| `POST /servers/heartbeat` | `{server}` every second | `{assignment}` or 404 (unknown: register again) |
| `POST /servers/ready` | `{server, match}` once the map is loaded for the match | 200 / 409 |
| `POST /servers/finished` | `{server, match}` when the match is over | 200 / 409 |
| `GET /servers/state` | | Debug dump of players, parties and servers |

An assignment is `{match, mode, map, perSide, players: [{id, name, team, ticket}]}`. If it disappears from the
heartbeat reply before the server reported ready, the match was called off: go back to idle.
A server that misses heartbeats for `ServerTimeoutSeconds` is dropped; one that isn't ready within
`ServerReadySeconds` has its match called off.
