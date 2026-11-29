# CLAUDE.md

## Project

**Squad Command** — a low-poly WW2 multiplayer real-time strategy game (squad-based, grid maps, ELO-ranked) for PC/Steam.

- **Engine:** Unreal Engine 5.8.4, an *installed* build at `C:\Program Files\Epic Games\UE_5.8` (it has `Engine/Build/InstalledBuild.txt`; `EngineAssociation` in `Unreal.uproject` is `"5.8"`, the launcher install's ID; the old GUID was not registered in `HKCU\SOFTWARE\Epic Games\Unreal Engine\Builds`, so the shortcut asked to rebuild modules and the launcher offered to convert the project). It cannot build a packaged `Server` target; that needs a source-built engine.
- **Project file:** `Unreal.uproject`, single runtime C++ module `Unreal` in `Source/Unreal/` (unity builds off: files keep file-local helpers).
- **Targets:** `Source/Unreal.Target.cs` (game), `Source/UnrealEditor.Target.cs` (editor). A `Server` target will be needed for dedicated servers.

## Multiplayer-only: develop and test against a dedicated server

The game is multiplayer only. Never treat Standalone play as proof that something works.

**Rule: every test and every demo runs in a local multiplayer environment.** That means a dedicated server with networked clients: Play-in-Editor in *Play As Client* mode, or `Scripts/LocalMultiplayer.ps1`. Never run a test, demo, verification or screenshot in Standalone PIE or a single local game. This includes the `squad.Demo*` console demos and any new ones.
- Run gameplay on the **server**. Give orders from a **client**, as a player would. Check results on **every** world: the server and each client.
- Bot-only balancing batches (`Scripts/AIMatchBatch.ps1`) run on dedicated-server processes, so they count. Anything about what a player sees or does also needs at least one connected client.
- If something can only be shown in Standalone, say so and ask first. Report it as unverified in multiplayer.

- **Play-in-Editor** defaults (`Config/DefaultEditorPerProjectUserSettings.ini`) to *Play As Client*: an in-editor dedicated server plus 2 clients, one process, mild lag/loss emulation. Editor Python tests should run this way and check results on the **client** worlds (replicated state), not only on the server.
- **Separate processes:** `Scripts/LocalMultiplayer.ps1` starts a dedicated server (`-server`) and N clients (`-game 127.0.0.1`), with logs in `Saved/Logs/LocalMP_*.log`; `-Lag` adds packet lag/loss, `-Stop` closes them. These use the DLLs on disk, so build with UBT first (Live Coding only patches the open editor). A client that fails to connect times out and **falls back to a local single-player map**, so check the server log for `Join succeeded`.
- **How soldiers replicate:** `ASoldier` simulates only on the server (`Tick` → `HasAuthority`) and copies its live fields into one replicated `FSoldierNetState` each tick (`WriteNetState`); clients copy it back (`ReadNetState`) and only animate (`TickClient`). A new field that the HUD, animation or labels read must be added to `FSoldierNetState` and to both functions. One-off effects (tracer, gunshot, reload sound) are `NetMulticast` RPCs.
- **Orders:** every public order method on `ASoldier` (`MoveToCell`, `OrderAttack`, `ThrowGrenadeAt`, …) starts with `if (!HasAuthority())` and forwards through `ForwardOrder` → `ASquadPlayerController::QueueSoldierOrder` → `ServerSoldierOrder` → `ASoldier::ExecuteOrder`. A new order needs an `ESoldierOrderType`, the forward, and a case in `ExecuteOrder`. Server RPCs validate ownership and never `check()` on client input.
- **Teams, squads and bots:** a team can hold several squads (`ASoldier::SquadId`; `squad.SquadsPerTeam` copies the level's squad, one per player). `ASquadGameMode::PostLogin` puts each player on the team with fewer players, gives them the first squad no other player commands (`ASquadPlayerController::PlayerSquadId`) and takes over that squad's bot (one `ASquadBot` per uncommanded squad); a dedicated server starts the match once `squad.MinPlayers` (default 1) have joined.
- **Playtests with friends:** `Docs/Playtest.md`. Main route: a Google Cloud Windows VM runs the editor-binary dedicated server. `CloudSetup.ps1` creates it once (writes the uncommitted `Scripts/Playtest/cloud.json`); `Release.ps1` builds, packages and publishes a build to it; `CloudServer.ps1` starts / stops / reports; the VM's `Cloud/VmAgent.ps1` follows `server.json` in the server bucket. Kept cheap: no reserved IP by default (a new address per start, which `CloudServer.ps1 -Start` writes into `latest.json` for `Join.bat`; `-StaticIp` reserves one), a 64 GB disk, and the agent shuts the VM down after `idleStopMinutes` (default 45) with no players. Server and client carry one build ID: the server's `squad.BuildId` refuses other `?Build=` clients in `ASquadGameMode::PreLogin`, and `USquadJoinError` + `ASquadHUD::DrawJoinError` show the reason on the offline map. Friends' `Join.bat` runs `Client/Play.ps1`, which self-updates from `latest.json`. `squad.RestartAfterMatch` (dedicated server) reloads the map after a result or when everyone leaves. Home-hosting alternative: `PackageClient.ps1 -HostAddress` + `HostServer.ps1` (`-Players` sets `squad.MinPlayers`). Test the cloud scripts with a `cloud.json` whose buckets are local folders (`VmAgent.ps1 -Bucket <folder> -Root <folder> -SkipPrereqs`). Runtime-loaded folders must be in `DirectoriesToAlwaysCook` (`DefaultGame.ini`), and any logged `Error` fails the cook.
- **AI test matches (balancing):** `Scripts/AIMatchBatch.ps1` runs bot-only matches on server-only processes (fixed 30 Hz step, ~1 min for 10 4v4 matches) with `squad.MatchStats 1` (`USquadMatchStats`, server only) writing `Saved/MatchStats/*.json` + `_shots.csv` + `_track.csv` (positions every 0.5 s, for the rush measure); `Scripts/Tests/analyze_match_stats.py` (run with the engine's bundled Python, none on PATH) makes the tables. Reviews go in `Docs/Balancing/`. See GDD §11.2.
- **Watching a bot match:** `Scripts/WatchAIMatch.ps1` (default 4v4) builds with UBT, starts a dedicated server with `squad.BotsKeepSquads 1` (bots run every squad, a joining player only watches) and a maximised client with `squad.RevealAll 1`. It plays the DLLs on disk, so the build is skipped (warning) while the editor is open; `-Stop` closes it. Keep it working when bots, squads or match start change.
- **Projectile combat (the default combat model, GDD §16):** `squad.Ballistics` (server cvar, default 1, replicated via `ASquadGameState::bBallistics`; 0 brings back the hit-chance rolls of §5.3 for comparison) replaces the hit-chance roll with server-simulated rounds (`UBallisticsSubsystem`, `Ballistics.cpp`) hitting analytic soldier hit spheres (`ASoldier::GetHitShapes`, `SoldierBallistics.cpp`) and grid cover slabs. Tuning in `UBallisticsData` and `UWeaponData::SpreadMrad`. `squad.BallisticsProbe` logs every soldier's estimate per world; `AIMatchBatch.ps1 -Rolls` / `WatchAIMatch.ps1 -Rolls` run bot matches with the old rolls.
- **Testing from editor Python:** UE runs RPCs called from editor scripts locally, so every client→server call goes through `ASquadPlayerController::CallServer` (sent on the controller's next tick): use it for any new Server RPC too. Call order methods on a **client** world's soldier or controller and read results on every world (`Scripts/Tests/net_probe.py` prints all of them). Set up a scenario on the **server** world with the soldier debug hooks (`DebugTeleportTo`, `DebugInjure`, `DebugKill`, `DebugStun`). The Aura Python tool can run a script twice, so make setup steps idempotent (a second `DebugInjure` kills). `ASoldier::GetStatusMessage()` shows why the server refused an order, build refusals log `Build refused: …`, and `LogSquadGrenade` logs each grenade's flight per machine.
- **Feedback for the player** from a Server RPC must go back through a Client RPC (e.g. `ClientBuildFeedback`); state set on the server's copy of a controller never reaches the player.
- **In-game UI (GDD §13.4):** "tactical glass" look. New screens are UMG widgets built in C++ (tree built in `RebuildWidget`, no Blueprint assets) on the `SquadUI` style kit (`SquadUIStyle.h`: tokens `Accent`, `TextHi/Lo/Faint`, `Good/Warn/Danger`, `PanelFill`, `Edge`; `MakePanel` = cut-corner glass via `USquadGlassPanel`; `FSquadHUDPainter::Glass` / `ASquadHUD::DrawGlass` for painted and canvas panels). Fonts are runtime `UFont`s built from the OFL .ttf files in `Content/UI/Fonts` (`SquadUI::FontAsset`, staged via `DirectoriesToAlwaysStageAsUFS`). `USquadHUDWidget` paints the squad bar, score bar, kill feed and notices (Slate, `SquadHUDPaint.h`), takes no clicks and writes the card boxes into `ASquadHUD` for the controller's selection. The minimap, tactical map, menus and wheels are still canvas; `ASquadHUD::DrawText` / `GetTextSize` hide AHUD's to draw canvas text in the SquadUI fonts (Slate font info needs the engine Roboto font asset on canvas: the default composite font draws nothing). The debrief (`USquadDebriefWidget`, GDD §11.4) reads `FMatchDebrief`, which the server records in `SquadGameModeDebrief.cpp` and replicates on the game state only at match end. To test it quickly: `LocalMultiplayer.ps1` with `squad.MatchTime=75`, `squad.SquadsPerTeam=2`, `squad.MinPlayers=2`.
- **Main menu & lobby (GDD §3, §14.5):** the game starts on `/Game/Maps/MainMenu` (built from Farmstead by `Scripts/Maps/build_main_menu.py`; `ASquadMenuGameMode`, `USquadLobbyWidget`); dedicated servers default to Farmstead (`ServerDefaultMap`). Parties and matchmaking run on our own lobby service, `Backend/LobbyService` (ASP.NET Core, no packages; protocol in its `PROTOCOL.md`, protocol test `Tests/lobby_test.mjs` with node). Clients: `USquadLobbySubsystem` (game instance, WebSocket kept open through matches; `-Lobby=`, `-PlayerName=`, `-LobbyAuto="invite Bravo; queue opens"` for scripted tests, console `squad.Lobby <cmd>`). Servers started with `-Lobby=http://...` are matchmade (`USquadLobbyServerLink`): they load the map per assignment, `ASquadGameMode::PreLogin` admits only `?Ticket=` holders, teams come from the ticket, and after the match everyone returns to the menu. Plain servers (playtests, `LocalMultiplayer.ps1`) are unchanged. Test end to end with `Scripts/LocalLobby.ps1` (service + matchmade server + clients on the menu; logs `Saved/Logs/Lobby_*.log`).
- **Pre-deployment (GDD §10.7):** matches open in `EMatchPhase::Deployment` (`ASquadGameState`; `SquadGameModeDeploy.cpp`), default 180 s, `squad.DeployTime 0` skips it (bot batches and `WatchAIMatch.ps1` do unless `-Deploy`). `ASoldier::IsDeploymentLocked` / `IsCellAllowedNow` gate combat and moves outside the DZ; a new combat action must check it too. The supply pool, stashes and fits live on the team-only `ATacticalPlan` (`TacticalPlanSupply.cpp`); UI is `USquadDeployWidget`. Test: `Scripts/Tests/deploy_pie_test.py` (Play As Client, writes `Saved/Logs/deploy_pie_test.txt`).
- **Art direction (GDD §2.2):** stylised low-poly diorama, painted finish; soldiers stay as they are. Map lighting is one preset in `Scripts/Art/apply_diorama_lighting.py` (sun, sky light, fog, unbound `DioramaPost` post-process volume), applied to every map in the full editor (`attrib -r Content/Maps/*.umap` first). Floor colours live in `Scripts/Materials/build_floor_materials.py`. Check looks from a `LocalMultiplayer.ps1` client.
- **Dedicated-server pitfalls:** a level-placed component with collision off is not loaded on a dedicated server unless `AlwaysLoadOnServer = true`. Text render components have no font there, so keep them unloaded and null-check them (`ASoldier::HasLabels`, `AGridZoneActor::HasVisuals`, `AC4Charge::HasLabel`). Gate cosmetic work with `IsRunningDedicatedServer()` or `GetNetMode() == NM_DedicatedServer`.

## Game Design Document

The authoritative design spec is **[Docs/GDD.md](Docs/GDD.md)**. Read it before implementing or changing any gameplay system, and follow its numbers (weapon stats, stress values, grenade radii, movement speeds, ELO/K-factors) exactly unless told otherwise.

- If an implementation decision changes or clarifies the design, update `Docs/GDD.md` (and bump its version/changelog) in the same change.
- If the GDD is ambiguous or contradicts itself, ask rather than guess.

## Key design constraints (summary — GDD is the source of truth)

- **Server-authoritative multiplayer.** Dedicated servers own all gameplay state, line of sight, stress and hit-chance RNG. Clients send orders via Server RPCs and render replicated state. Never compute hit rolls, damage or ELO on the client.
- **Grid-based.** 1 grid cell = 1 m = **100 Unreal units**. Movement, pathfinding, cover, LOS and grenade targeting work on grid coordinates.
- **One squad per player** (Standard Squad: 4 soldiers, M1 Garand / Gewehr 43, 70 rounds, 5 grenades, 1 medkit each).
- **Data-driven balancing.** Keep weapon/squad/stress tuning values in Data Assets or DataTables, not hard-coded.
- **Input** uses Enhanced Input (controls listed in GDD §13).
- **Backend:** GCP — GKE + Agones (game servers), Open Match (matchmaking), Cloud Spanner (persistence), Cloud Functions/Run (post-match ELO).

## Folders

- `Source/` — C++ code.
- `Content/` — Unreal assets.
- `Config/` — `DefaultEngine.ini`, `DefaultGame.ini`, `DefaultInput.ini`, `DefaultEditor.ini`, `DefaultEditorPerProjectUserSettings.ini` (PIE net mode).
- `Scripts/` — editor Python map builders and `LocalMultiplayer.ps1`, `Playtest/` (friends' playtest kit).
- `SourceArt/` — raw art sources (e.g. `SourceArt/Characters`) before import.
- `Docs/` — design documentation (GDD). `Docs/Predecessors.md` notes the games Squad Command adapts (Chain of Command, Call of Combat, Divided We Fall) and the lessons from them.
- Do not edit `Binaries/`, `Intermediate/`, `DerivedDataCache/` or `Saved/` — they are generated.

## Standing permissions

Claude may do the following without asking first:

- **Run Python** in the Unreal Editor (editor scripting, Play-mode tests).
- **Compile and load C++**: Live Coding, and UnrealBuildTool builds of the project's targets.
- **Restart the full Unreal Editor**: save, close, rebuild and reopen it on the same level. Always the full editor, never headless.
- **Run shell commands** (PowerShell).
- **Run Bash commands.**
- **Edit existing Blueprint graphs.**
