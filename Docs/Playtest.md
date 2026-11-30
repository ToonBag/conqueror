# Playtesting with friends

How to run a Squad Command playtest over the internet before the real hosted backend (GDD §14) exists.
Friends run a packaged game client; the dedicated server runs either **on a small Google Cloud VM**
(recommended: nothing to set up on your router, nothing for friends to install, builds update themselves) or
**on your own PC** (free, but needs port forwarding or Tailscale).

It is the same server-authoritative setup as the local multiplayer environment (`CLAUDE.md`). The server is
the editor binary in `-server` mode, because the installed engine can't package a server; a source-built
engine would allow a small Linux server instead.

**Scripts need PowerShell to allow them.** This PC's execution policy blocks `.ps1` files by default. Either
run each one as `powershell -ExecutionPolicy Bypass -File .\Scripts\Playtest\Release.ps1`, or allow your
own scripts once with `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned`. Friends' `Join.bat` already
bypasses it for its own launcher.

## Cloud server (recommended)

### What it is

| Piece | What it does |
|---|---|
| Windows Server VM (`e2-standard-2`, 64 GB disk, London) | Runs the **lobby service** (GDD §14.5) and one **matchmade dedicated server**. Its agent (`Scripts/Playtest/Cloud/VmAgent.ps1`) keeps both on the newest build, restarts them if they crash, reports status, and shuts the VM down after 45 minutes with nobody in the lobby or on the server. |
| Firewall rules | UDP 17777 (game) and TCP 7350 (lobby) open to everyone, so there are no friends' IPs to list. The VM gets a new address at every start; `CloudServer.ps1 -Start` writes it into `latest.json`, where friends' `Join.bat` reads it (`CloudSetup.ps1 -StaticIp` reserves a fixed one instead, ~$7/month). |
| `<project>-squad-server` bucket (private) | The server's files (engine ~15 GB once, project files per build), its settings (`server.json`) and status. |
| `<project>-squad-client` bucket | Game zips and `latest.json`, readable by anyone with the link (not listable). |

`Join.bat` starts the game on the **main menu**, signed in to the VM's lobby: players type a name the first
time, party up (invite by name), the leader picks a map (or *Any map*) and presses **Find match** on Opens.
The lobby sends the match to the dedicated server, which loads the map for those players; after the debrief
everyone goes back to the menu. On this server an Opens match starts with **one player a side after 15 s**
(bots play missing squads), so two friends can play each other straight away (`Release.ps1 -OpensMinPerSide
2 -OpensFillSeconds 60` brings back the GDD's numbers). One server means one match at a time; other parties
wait for a free server.

Strangers who find the address can sign in and queue but can't reach anything else: the VM holds nothing
personal. The lobby refuses other builds, and the server admits only players the lobby sent.

**Cost** (approximate; check Google's pricing calculator): about $0.18 an hour while the VM runs (including
the Windows licence and its address), so a 3-hour session costs well under $1. When stopped you pay only for
the disk (~$7/month) and the stored files (~$0.40/month). Each friend downloading a 550 MB build costs about
$0.07. Stop the VM after each session (`-Stop`); if you forget, it stops itself after 45 minutes with no
players (`CloudServer.ps1 -IdleStop <minutes>`, 0 = never). A new VM with nothing released stops itself
30 minutes after boot. A budget alert in the Cloud console (Billing → Budgets & alerts) is a good safety net.

### Once: set up Google Cloud (about 30 minutes)

1. Create a Google Cloud account at <https://console.cloud.google.com>, create a project (note its
   **project ID**, e.g. `squad-playtest-123456`) and turn on billing for it. A free-trial account can't run
   Windows VMs: activate the full (paid) account first (Billing → *Activate full account*); unused trial
   credit still applies.
2. Install the Google Cloud CLI for Windows (<https://cloud.google.com/sdk/docs/install>), then in a new
   PowerShell: `gcloud auth login`.
3. Run the setup with your project ID. It creates the buckets, firewall rules and VM, and writes
   `Scripts/Playtest/cloud.json` (not committed: it names your project):
   ```powershell
   .\Scripts\Playtest\CloudSetup.ps1 -ProjectId squad-playtest-123456
   ```
4. Publish the first build (below). The first one uploads the engine (~15 GB, about an hour on a typical home
   upload), then start the VM (`CloudServer.ps1 -Start`): it downloads the engine (10–20 min) before the
   server first starts. The VM only picks up releases while it runs; a stopped VM catches up at its next start.

### Each build: release

Close the editor (Live Coding blocks the build), commit, then:

```powershell
.\Scripts\Playtest\Release.ps1
```

It builds the server code, packages the client, publishes the lobby service (self-contained, so the VM needs
no .NET; needs the .NET 9 SDK on this PC), stamps everything with one build ID (`<date>-<time>-<commit>`),
uploads what changed, switches the VM over (lobby and server restart within ~15 s, ending a match in
progress) and publishes the zip. About 5–15 minutes, unattended. Friends just run `Join.bat` again: it sees
the new build, downloads it, replaces their copy (keeping their settings and logs) and opens the menu.

The lobby refuses any other build with a message telling the player to run `Join.bat` again, so nobody plays
a mismatched client.

### Each session

```powershell
.\Scripts\Playtest\CloudServer.ps1 -Start     # boot the VM; lobby and server are up 2-3 minutes later
.\Scripts\Playtest\CloudServer.ps1            # status: build, lobby sign-ins, players, recent joins / results
.\Scripts\Playtest\CloudServer.ps1 -Stop      # afterwards: stop paying for the VM
```

- **Settings:** match size comes from the queue (above). `CloudServer.ps1 -NoBots` / `-Bots`,
  `-IdleStop <minutes>`; settings are kept for later releases. Changing them restarts lobby and server.
- **Address:** new at every start. Friends' `Join.bat` picks it up from `latest.json`, so start the VM before
  they run it. `CloudServer.ps1` prints the current one.
- **New friends:** send them the newest zip (`Playtest\SquadCommand-Playtest-<build>.zip`, or the download
  link `Release.ps1` prints). After that, `Join.bat` keeps them up to date.
- **Logs:** `CloudServer.ps1 -Log` shows the server log's end; `-Log -Lobby` the lobby's, `-Log -Agent` the
  VM agent's.

### When something goes wrong

- *Status says no report yet / stale:* the VM is still booting, or stopped. A brand-new VM waits for the first
  release, and after an engine upload it downloads ~15 GB before starting the server.
- *Menu says it can't reach the lobby:* the VM is stopped (it may have stopped itself when idle) or still
  booting, or the friend ran `Join.bat` before `-Start` and has the old address: run it again.
- *Lobby refuses the sign-in (build):* an old build: run `Join.bat` again.
- *Match found but the friend lands on an offline map:* check `CloudServer.ps1 -Log` for the refusal.
- To look inside the VM: the agent's log is `C:\SquadServer\Logs\agent.log`, the server's
  `C:\SquadServer\Logs\Server.log` and the lobby's `C:\SquadServer\Logs\Lobby.log`. You can open them over RDP (set a Windows password in the VM's page of
  the Cloud console and add a firewall rule for TCP 3389 from your own IP only).

## Home server (alternative)

Free, but friends must reach your PC: forward **UDP 17777** on your router to this PC (and allow it in the
Windows firewall, ideally only from friends' IPs), or have everyone install Tailscale. `HostServer.ps1`
checks the firewall and prints the rule to add.

```powershell
.\Scripts\Playtest\PackageClient.ps1 -HostAddress <your public or Tailscale IP>   # each build; send friends the zip
.\Scripts\Playtest\HostServer.ps1                              # 1v1, starts when 2 players have joined
.\Scripts\Playtest\HostServer.ps1 -SquadsPerTeam 2 -Players 4  # 2v2
.\Scripts\Playtest\HostServer.ps1 -Stop                        # when you are done
```

- `HostServer.ps1` only lets in the newest packaged build (`Playtest\last-build.json`); `-NoBuildCheck`
  lets any build in. It runs the C++ in `Binaries\`, so build the editor target first if you changed code;
  it warns when the source is newer.
- There is no self-update here: after a change, repackage and resend the zip.
- To play yourself, unzip the same build and run `Join.bat` with `127.0.0.1`.

## For friends

1. Unzip, run `Join.bat` (type the host's address if asked). It updates the game first when the host has
   published a newer build, and the first time installs the Microsoft Visual C++ runtime if the PC lacks it
   (bundled in `Redist\`; Windows asks for permission). If Windows says it protected your PC, click
   *More info* → *Run anyway*.
2. **Cloud server:** the game opens on the main menu. Sign in with a name, invite friends by name in the PARTY
   panel, and the leader picks a map and presses **Find match** on Opens. *Can't reach the lobby* means the
   VM isn't running. The zip's `README-PLAYTEST.txt` says the same for friends.
3. **Home server:** seeing the map but nobody else means you are in an offline copy: a red box says why if the
   server refused you. Close it and run `Join.bat` again, or check with the host.
4. Bug reports: say what happened and when, and send `Unreal\Saved\Logs\Unreal.log` from the game folder.

The client package cooks every map in `MapsToCook` (`DefaultGame.ini`): a map missing there can't be played
from a packaged client even if the lobby's pool (`Backend/LobbyService/appsettings.json`) offers it.

## Limits of this setup

- No login: anyone who can reach the port can join (the cloud server holds nothing else of value).
- Every client is sent every soldier's position, even hidden ones (a cheater could read them). Fine among
  friends; to be fixed before public tests.
- Development build: everyone has the debug menu (F6) and console (`~`). The server refuses debug actions
  (heal, kill, teleport…) unless started with `squad.AllowDebugMenu 1`, but **Reveal all** only changes what a
  client draws, so it works for anyone (see the point above). Agree house rules.
- Friends download the whole client (~550 MB) for every build; smaller patches or Steam delivery come later.
