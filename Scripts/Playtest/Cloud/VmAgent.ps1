<#
.SYNOPSIS
  Runs on the cloud playtest VM (started at boot by VmStartup.ps1). Keeps the Squad Command dedicated server
  running the build that Release.ps1 last deployed, and, when server.json has a "lobby" section, the lobby service
  next to it: players sign in from the main menu, party up and queue, and the lobby hands each match to the
  dedicated server (started with -Lobby, so it is matchmade: GDD 3.4.1, 14.5).

  Every few seconds it reads server.json from the server bucket. When the engine or build in it changes, it
  stops the server, downloads the new files and starts it again; when the settings change it restarts; when
  the server process has exited (crash) it starts it again. It writes status/status.json and
  status/server.log back to the bucket for CloudServer.ps1 -Status.

  Testing on this PC: -Bucket <local folder> -Root <scratch folder> -SkipPrereqs (see Docs/Playtest.md).
#>
param(
    [string]$Bucket = "",                 # gs://name, or a local folder for tests. Default: the VM's 'squad-bucket' metadata.
    [string]$Root = "C:\SquadServer",
    [int]$PollSeconds = 15,
    [switch]$SkipPrereqs,
    [switch]$Once                         # one pass then exit (tests)
)

# On the VM CloudCommon.ps1 sits next to this script; in the repo it is one folder up.
$Common = Join-Path $PSScriptRoot "CloudCommon.ps1"
if (-not (Test-Path $Common)) { $Common = Join-Path $PSScriptRoot "..\CloudCommon.ps1" }
. $Common
$ErrorActionPreference = "Stop"

if (-not $Bucket) {
    $Bucket = Invoke-RestMethod -Headers @{ "Metadata-Flavor" = "Google" } `
        -Uri "http://metadata.google.internal/computeMetadata/v1/instance/attributes/squad-bucket"
}
$UE = Join-Path $Root "UE"
$Proj = Join-Path $Root "Project"
$Logs = Join-Path $Root "Logs"
$StateFile = Join-Path $Root "state.json"
$AgentLog = Join-Path $Logs "agent.log"
$ServerLog = Join-Path $Logs "Server.log"
$LobbyDir = Join-Path $Root "Lobby"
$LobbyData = Join-Path $Root "LobbyData"
$LobbyLog = Join-Path $Logs "Lobby.log"
New-Item -ItemType Directory -Force $Root, $Logs | Out-Null

function Write-AgentLog([string]$Message) {
    $line = "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] $Message"
    Add-Content -Path $AgentLog -Value $line
    Write-Host $line
}

function Read-State {
    $s = if (Test-Path $StateFile) { Get-Content $StateFile -Raw | ConvertFrom-Json } else { [pscustomobject]@{ engine = ""; build = ""; config = ""; pid = 0 } }
    if (-not $s.PSObject.Properties["lobbyPid"]) { $s | Add-Member -NotePropertyName lobbyPid -NotePropertyValue 0 }
    $s
}
function Save-State($s) { $s | ConvertTo-Json | Set-Content $StateFile -Encoding UTF8 }

function Get-ServerProcess($s) {
    if (-not $s.pid) { return $null }
    $p = Get-Process -Id $s.pid -ErrorAction SilentlyContinue
    if ($p -and $p.ProcessName -eq "UnrealEditor") { return $p }
    $null
}

function Stop-Server($s) {
    $p = Get-ServerProcess $s
    if ($p) {
        Write-AgentLog "Stopping the server (pid $($p.Id))."
        Stop-Process -Id $p.Id -Force
        $p.WaitForExit(30000) | Out-Null
    }
    $s.pid = 0
}

function Get-LobbyProcess($s) {
    if (-not $s.lobbyPid) { return $null }
    $p = Get-Process -Id $s.lobbyPid -ErrorAction SilentlyContinue
    if ($p -and $p.ProcessName -eq "LobbyService") { return $p }
    $null
}

function Stop-Lobby($s) {
    $p = Get-LobbyProcess $s
    if ($p) {
        Write-AgentLog "Stopping the lobby service (pid $($p.Id))."
        Stop-Process -Id $p.Id -Force
        $p.WaitForExit(15000) | Out-Null
    }
    $s.lobbyPid = 0
}

function Start-Lobby($s, $cfg) {
    $exe = Join-Path $LobbyDir "LobbyService.exe"
    if (-not (Test-Path $exe)) { throw "The lobby service is missing ($exe): release again." }
    New-Item -ItemType Directory -Force $LobbyData | Out-Null
    if (Test-Path $LobbyLog) { Move-Item $LobbyLog (Join-Path $Logs "Lobby-previous.log") -Force }
    $l = $cfg.lobby
    $lobbyArgs = @("--Urls=http://0.0.0.0:$($l.port)", "--Lobby:DataDir=`"$LobbyData`"", "--Lobby:ServerKey=$($l.key)",
        "--Lobby:BuildId=$($cfg.build)", "--Lobby:OpensMinPerSide=$($l.opensMinPerSide)", "--Lobby:OpensFillSeconds=$($l.opensFillSeconds)")
    # Content root = the lobby folder, so it finds its appsettings.json (map pool, defaults).
    $p = Start-Process $exe -ArgumentList $lobbyArgs -WorkingDirectory $LobbyDir -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput $LobbyLog -RedirectStandardError (Join-Path $Logs "Lobby.err.log")
    $s.lobbyPid = $p.Id
    Write-AgentLog "Started the lobby service on TCP $($l.port) (build $($cfg.build), Opens from $($l.opensMinPerSide) a side after $($l.opensFillSeconds) s), pid $($p.Id)."
}

function Get-LobbyOnline($cfg) {
    # Players signed in to the lobby (in the menu or in a match); -1 if it can't be asked.
    if (-not $cfg -or -not $cfg.lobby) { return -1 }
    try {
        $st = Invoke-RestMethod -Uri "http://127.0.0.1:$($cfg.lobby.port)/servers/state" -Headers @{ "X-Server-Key" = $cfg.lobby.key } -TimeoutSec 3
        return @($st.online).Count
    } catch { return -1 }
}

function Get-PublicAddress {
    # The VM's external IP (new at every start without a reserved address): matchmade players connect to it.
    if (-not (Test-IsGcs $Bucket)) { return "127.0.0.1" }
    try {
        (Invoke-RestMethod -Headers @{ "Metadata-Flavor" = "Google" } -TimeoutSec 5 `
            -Uri "http://metadata.google.internal/computeMetadata/v1/instance/network-interfaces/0/access-configs/0/external-ip").Trim()
    } catch { "" }
}

function Start-Server($s, $cfg) {
    $exe = Join-Path $UE "Engine\Binaries\Win64\UnrealEditor.exe"
    $uproject = Join-Path $Proj "Unreal.uproject"
    if (Test-Path $ServerLog) { Move-Item $ServerLog (Join-Path $Logs "Server-previous.log") -Force }
    $serverArgs = @("`"$uproject`"", $cfg.map, "-server", "-port=$($cfg.port)", "-log", "-unattended", "-nosplash",
        "-abslog=`"$ServerLog`"",
        "-ini:Engine:[ConsoleVariables]:squad.BuildId=$($cfg.build)",
        "-ini:Engine:[ConsoleVariables]:squad.MinPlayers=$($cfg.players)",
        "-ini:Engine:[ConsoleVariables]:squad.SquadsPerTeam=$($cfg.squadsPerTeam)",
        "-ini:Engine:[ConsoleVariables]:squad.RestartAfterMatch=$($cfg.restartAfterMatch)")
    if ($cfg.noBots) { $serverArgs += "-ini:Engine:[ConsoleVariables]:squad.Bot=0" }
    if ($cfg.lobby) {
        # Matchmade: registers with the lobby on this VM; players are sent to the VM's public address.
        $serverArgs += @("-Lobby=http://127.0.0.1:$($cfg.lobby.port)", "-LobbyKey=$($cfg.lobby.key)")
        $public = Get-PublicAddress
        if ($public) { $serverArgs += "-LobbyAddress=$public" }
    }
    $p = Start-Process $exe -ArgumentList $serverArgs -PassThru -WindowStyle Hidden
    $script:ServerProc = $p
    $s.pid = $p.Id
    Write-AgentLog "Started the server: build $($cfg.build), $($cfg.players) player(s) to start, $($cfg.squadsPerTeam) squad(s) per team, pid $($p.Id)."
}

function Install-Prereqs {
    # Without the Visual C++ runtime UnrealEditor.exe exits at once, before it writes a log.
    # UE 5.8 ships vc_redist.x64.exe (+ GameInputRedist.msi); older engines shipped UEPrereqSetup_x64.exe.
    $marker = Join-Path $Root "prereqs-v2.done"
    if ($SkipPrereqs -or (Test-Path $marker)) { return }
    $redist = Join-Path $UE "Engine\Extras\Redist\en-us"
    $setup = Join-Path $redist "UEPrereqSetup_x64.exe"
    $vc = Join-Path $redist "vc_redist.x64.exe"
    $gameInput = Join-Path $redist "GameInputRedist.msi"
    if (Test-Path $setup) {
        Write-AgentLog "Installing the Unreal prerequisites."
        Start-Process $setup -ArgumentList "/quiet", "/norestart" -Wait
    }
    if (Test-Path $vc) {
        $p = Start-Process $vc -ArgumentList "/install", "/quiet", "/norestart" -Wait -PassThru
        Write-AgentLog "Installed the Visual C++ runtime (exit $($p.ExitCode); 0, 1638 and 3010 are fine)."
    }
    if (Test-Path $gameInput) {
        $p = Start-Process "msiexec.exe" -ArgumentList "/i", "`"$gameInput`"", "/quiet", "/norestart" -Wait -PassThru
        Write-AgentLog "Installed GameInput (exit $($p.ExitCode))."
    }
    if (-not (Test-Path $setup) -and -not (Test-Path $vc)) { Write-AgentLog "No prerequisite installer found under $redist." }
    Set-Content $marker "done"
}

function Open-Firewall($port, $lobbyPort) {
    # Only on the VM (Windows firewall there; the cloud firewall rules are made by CloudSetup.ps1).
    if (-not (Test-IsGcs $Bucket)) { return }
    if (-not (Get-NetFirewallRule -DisplayName "Squad Command playtest" -ErrorAction SilentlyContinue)) {
        New-NetFirewallRule -DisplayName "Squad Command playtest" -Direction Inbound -Protocol UDP -LocalPort $port -Action Allow | Out-Null
        Write-AgentLog "Opened UDP $port in the Windows firewall."
    }
    if ($lobbyPort -and -not (Get-NetFirewallRule -DisplayName "Squad Command lobby" -ErrorAction SilentlyContinue)) {
        New-NetFirewallRule -DisplayName "Squad Command lobby" -Direction Inbound -Protocol TCP -LocalPort $lobbyPort -Action Allow | Out-Null
        Write-AgentLog "Opened TCP $lobbyPort in the Windows firewall."
    }
}

function Get-PlayerCount($lines) {
    # The newest "N player(s) connected" line, reset to 0 when the map (re)loads.
    $last = $lines | Select-String -Pattern "(\d+) player\(s\) connected|Restarting the map|Bringing World" | Select-Object -Last 1
    if ($last -and $last.Matches[0].Groups[1].Success) { return [int]$last.Matches[0].Groups[1].Value }
    0
}

function Get-IdleStopMinutes($cfg) {
    # server.json's idleStopMinutes (0 = never); 45 when absent or before the first deploy.
    if ($cfg -and $cfg.PSObject.Properties["idleStopMinutes"]) { return [int]$cfg.idleStopMinutes }
    45
}

function Publish-Status($s, $cfg, [string]$note) {
    $running = [bool](Get-ServerProcess $s)
    $players = 0; $events = @()
    if (Test-Path $ServerLog) {
        $lines = Get-Content $ServerLog -Tail 4000 -ErrorAction SilentlyContinue
        $events = @($lines | Select-String -Pattern "player\(s\) connected|Match starts|MATCH OVER|Restarting the map|Refused|Bringing World|Fatal error|Assertion failed|Stopping the VM" |
            Select-Object -Last 25 | ForEach-Object { $_.Line })
        $players = Get-PlayerCount $lines
        Write-BucketFile $ServerLog (Join-BucketPath $Bucket "status/server.log")
    } else {
        # No -abslog file: the editor may have logged to its default place (or not started at all).
        $fallback = Join-Path $Proj "Saved\Logs\Unreal.log"
        if (Test-Path $fallback) { Write-BucketFile $fallback (Join-BucketPath $Bucket "status/server.log") }
    }
    if (Test-Path $LobbyLog) {
        Write-BucketText ((Get-Content $LobbyLog -Tail 300 -ErrorAction SilentlyContinue) -join "`r`n") (Join-BucketPath $Bucket "status/lobby.log")
    }
    # The agent's own log, for diagnosing the VM without RDP (CloudServer.ps1 -Log -Agent).
    if (Test-Path $AgentLog) {
        Write-BucketText ((Get-Content $AgentLog -Tail 200) -join "`r`n") (Join-BucketPath $Bucket "status/agent.log")
    }
    $status = [ordered]@{
        time = (Get-Date).ToUniversalTime().ToString("o"); running = $running; build = $s.build; engine = $s.engine
        players = $players; note = $note; settings = $cfg; events = $events
        lobbyRunning = [bool](Get-LobbyProcess $s); lobbyPlayers = (Get-LobbyOnline $cfg)
    }
    Write-BucketText ($status | ConvertTo-Json -Depth 4) (Join-BucketPath $Bucket "status/status.json")
}

Write-AgentLog "Agent started (bucket $Bucket, root $Root)."
$state = Read-State
$lastStatus = [datetime]::MinValue
# Idle stop: the VM shuts itself down (GCE then stops billing for it) after idleStopMinutes with no player
# connected, so a forgotten CloudServer.ps1 -Stop costs at most that long. Downloads count as busy.
$lastBusy = Get-Date
$failures = 0
while ($true) {
    $note = ""
    $cfg = $null
    try {
        $cfgText = Read-BucketText (Join-BucketPath $Bucket "server.json")
        if (-not $cfgText) {
            $note = "Waiting for the first deploy (Release.ps1)."
        } else {
            $cfg = $cfgText | ConvertFrom-Json
            Open-Firewall $cfg.port $(if ($cfg.lobby) { $cfg.lobby.port } else { 0 })
            if ($cfg.engine -ne $state.engine) {
                Stop-Server $state
                Write-AgentLog "Downloading the engine ($($cfg.engine)); the first time takes a while."
                Sync-Folder (Join-BucketPath $Bucket "server/engine") $UE
                Install-Prereqs
                $state.engine = $cfg.engine; $state.config = ""; Save-State $state
                $lastBusy = Get-Date
            }
            if ($cfg.build -ne $state.build) {
                Stop-Server $state
                Stop-Lobby $state
                Write-AgentLog "Downloading build $($cfg.build)."
                Sync-Folder (Join-BucketPath $Bucket "server/project") $Proj
                if ($cfg.lobby) { Sync-Folder (Join-BucketPath $Bucket "server/lobby") $LobbyDir }
                $state.build = $cfg.build; $state.config = ""; Save-State $state
                $lastBusy = Get-Date
            }
            # The lobby first, so the dedicated server can register with it.
            $lobbyProc = Get-LobbyProcess $state
            if ($cfg.lobby -and (-not $lobbyProc -or $state.config -ne $cfgText)) {
                if ($lobbyProc) { Stop-Lobby $state }
                elseif ($state.config -eq $cfgText) { Write-AgentLog "The lobby service is not running (exited or crashed): starting it." }
                Start-Lobby $state $cfg
                Save-State $state
            } elseif (-not $cfg.lobby -and $lobbyProc) {
                Stop-Lobby $state
            }
            $proc = Get-ServerProcess $state
            if (-not $proc -or $state.config -ne $cfgText) {
                if ($proc) { Write-AgentLog "Settings changed: restarting the server." }
                elseif ($state.config) {
                    $code = if ($script:ServerProc -and $script:ServerProc.HasExited) { " (exit code $($script:ServerProc.ExitCode))" } else { "" }
                    Write-AgentLog "The server is not running (exited or crashed$code): starting it."
                }
                Install-Prereqs
                Stop-Server $state
                Start-Server $state $cfg
                $state.config = $cfgText; Save-State $state
            }
        }
        $failures = 0
    } catch {
        $failures++
        $note = "Error: $($_.Exception.Message)"
        Write-AgentLog $note
    }
    try {
        if ((Test-Path $ServerLog) -and (Get-PlayerCount (Get-Content $ServerLog -Tail 4000 -ErrorAction SilentlyContinue)) -gt 0) { $lastBusy = Get-Date }
        if ((Get-LobbyOnline $cfg) -gt 0) { $lastBusy = Get-Date } # Players in the main menu count too.
        $idleLimit = Get-IdleStopMinutes $cfg
        $idleFor = ((Get-Date) - $lastBusy).TotalMinutes
        if ($idleLimit -gt 0 -and $idleFor -ge $idleLimit -and (Test-IsGcs $Bucket)) {
            $note = "Stopping the VM: no players for $idleLimit minutes (CloudServer.ps1 -Start brings it back)."
            Write-AgentLog $note
            Publish-Status $state $cfg $note
            Stop-Server $state
            Stop-Lobby $state
            Save-State $state
            Stop-Computer -Force
            break
        }
    } catch { Write-AgentLog "Idle check failed: $($_.Exception.Message)" }
    if (((Get-Date) - $lastStatus).TotalSeconds -ge 30 -or $note -or $Once) {
        try { Publish-Status $state $cfg $note } catch { Write-AgentLog "Could not publish the status: $($_.Exception.Message)" }
        $lastStatus = Get-Date
    }
    if ($Once) { break }
    Start-Sleep -Seconds ([math]::Min(120, $PollSeconds * [math]::Max(1, $failures)))
}
