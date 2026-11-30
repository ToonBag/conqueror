<#
.SYNOPSIS
  Controls the cloud playtest server (see Docs/Playtest.md, "Cloud server").

.EXAMPLE
  ./Scripts/Playtest/CloudServer.ps1                  # status: VM, build, players, recent server events
  ./Scripts/Playtest/CloudServer.ps1 -Start           # start the VM before a session (the server is up ~2-3 min later)
  ./Scripts/Playtest/CloudServer.ps1 -Stop            # stop the VM after a session (stops the running cost)
  ./Scripts/Playtest/CloudServer.ps1 -Log             # the server log's last lines (-Agent / -Lobby: the VM agent's / lobby's log)
  ./Scripts/Playtest/CloudServer.ps1 -IdleStop 60     # minutes with nobody on the server or in the lobby before the VM stops itself
  ./Scripts/Playtest/CloudServer.ps1 -Players 4 -SquadsPerTeam 2   # change settings (restarts the server, ending a match)
  ./Scripts/Playtest/CloudServer.ps1 -NoBots / -Bots
#>
param(
    [switch]$Start,
    [switch]$Stop,
    [switch]$Log,
    [switch]$Agent,            # with -Log: the VM agent's log instead of the server's
    [switch]$Lobby,            # with -Log: the lobby service's log
    [int]$Players = 0,
    [int]$SquadsPerTeam = 0,
    [switch]$NoBots,
    [switch]$Bots,
    [int]$IdleStop = -1,       # minutes with no players before the VM stops itself; 0 = never
    [string]$Config = ""
)

. (Join-Path $PSScriptRoot "CloudCommon.ps1")
$ErrorActionPreference = "Stop"
$Cfg = Read-CloudConfig $Config
$Cloud = Test-IsGcs $Cfg.serverBucket

if ($Start -or $Stop) {
    if (-not $Cloud) { "Test config: no VM to start or stop."; return }
    if ($Start) {
        "Starting $($Cfg.vm)..."
        Invoke-Gcloud compute instances start $Cfg.vm "--zone=$($Cfg.zone)" "--project=$($Cfg.project)" --quiet | Out-Null
        # Without a reserved IP the address is new at every start: tell friends' Join.bat (latest.json).
        $Ip = Get-VmAddress $Cfg
        Set-ServerAddress $Cfg $Ip $Config
        "Started at $($Ip):$($Cfg.port). Windows boots and the server loads in about 2-3 minutes; check with ./Scripts/Playtest/CloudServer.ps1"
        $S = Read-BucketText (Join-BucketPath $Cfg.serverBucket "server.json")
        $S = if ($S) { $S | ConvertFrom-Json } else { $null }
        $Idle = if ($S -and $S.PSObject.Properties["idleStopMinutes"]) { [int]$S.idleStopMinutes } else { 45 }
        if ($Idle -gt 0) { "It stops itself after $Idle minutes with no players (change with -IdleStop <minutes>); stop it sooner with -Stop." }
        else { "Idle stop is off (-IdleStop 0): remember to stop it with -Stop." }
    } else {
        "Stopping $($Cfg.vm)..."
        Invoke-Gcloud compute instances stop $Cfg.vm "--zone=$($Cfg.zone)" "--project=$($Cfg.project)" --quiet | Out-Null
        "Stopped. You now pay only for the disk$(if ($Cfg.staticIp) { ' and the reserved IP' })."
    }
    return
}

if ($Players -gt 0 -or $SquadsPerTeam -gt 0 -or $NoBots -or $Bots -or $IdleStop -ge 0) {
    $Text = Read-BucketText (Join-BucketPath $Cfg.serverBucket "server.json")
    if (-not $Text) { throw "Nothing deployed yet: run ./Scripts/Playtest/Release.ps1 first." }
    $S = $Text | ConvertFrom-Json
    if ($Players -gt 0) { $S.players = $Players }
    if ($SquadsPerTeam -gt 0) { $S.squadsPerTeam = $SquadsPerTeam }
    if ($NoBots) { $S.noBots = $true }
    if ($Bots) { $S.noBots = $false }
    if ($IdleStop -ge 0) { $S | Add-Member -NotePropertyName idleStopMinutes -NotePropertyValue $IdleStop -Force }
    Write-BucketText ($S | ConvertTo-Json) (Join-BucketPath $Cfg.serverBucket "server.json")
    $IdleNow = if ($S.PSObject.Properties["idleStopMinutes"]) { [int]$S.idleStopMinutes } else { 45 }
    "Settings saved: starts at $($S.players) player(s), $($S.squadsPerTeam) squad(s) per team, bots $(if ($S.noBots) {'off'} else {'on'}), idle stop $(if ($IdleNow -gt 0) { "$IdleNow min" } else { 'off' })."
    "The server restarts with them within ~15 s (a match in progress ends)."
    return
}

if ($Log) {
    $Name = if ($Agent) { "agent" } elseif ($Lobby) { "lobby" } else { "server" }
    $Text = Read-BucketText (Join-BucketPath $Cfg.serverBucket "status/$Name.log")
    if (-not $Text) { "No $Name log yet."; return }
    ($Text -split "`r?`n") | Select-Object -Last 60
    return
}

# Status.
if ($Cloud) {
    $VmStatus = (Invoke-Gcloud compute instances describe $Cfg.vm "--zone=$($Cfg.zone)" "--project=$($Cfg.project)" --format="value(status)").Trim()
    if ($VmStatus -eq "RUNNING") { Set-ServerAddress $Cfg (Get-VmAddress $Cfg) $Config }
    "VM: $VmStatus$(if ($VmStatus -ne 'RUNNING') { '  (start it with -Start)' })"
}
"Server address: $($Cfg.ip):$($Cfg.port)$(if ($Cloud -and -not $Cfg.staticIp) { '  (changes at every start)' })"
$StatusText = Read-BucketText (Join-BucketPath $Cfg.serverBucket "status/status.json")
$LatestText = Read-BucketText (Join-BucketPath $Cfg.clientBucket "latest.json")
if (-not $StatusText) { "No status from the VM yet (it reports every 30 s once its agent runs)."; return }
$St = $StatusText | ConvertFrom-Json
$Age = [math]::Round(((Get-Date).ToUniversalTime() - [datetime]::Parse($St.time).ToUniversalTime()).TotalSeconds)
"Agent report: $Age s ago$(if ($Age -gt 120) { '  (stale: the VM may be stopped or still booting)' })"
"Server: $(if ($St.running) { 'running' } else { 'NOT running' }), build $($St.build), $($St.players) player(s) connected"
if ($St.settings -and $St.settings.lobby) {
    $LobbyPlayers = if ($St.PSObject.Properties["lobbyPlayers"] -and $St.lobbyPlayers -ge 0) { "$($St.lobbyPlayers) signed in" } else { "not answering" }
    "Lobby: $(if ($St.lobbyRunning) { 'running' } else { 'NOT running' }) on TCP $($St.settings.lobby.port), $LobbyPlayers (Opens from $($St.settings.lobby.opensMinPerSide) a side after $($St.settings.lobby.opensFillSeconds) s)"
}
if ($St.settings) { "Settings: starts at $($St.settings.players) player(s), $($St.settings.squadsPerTeam) squad(s) per team, bots $(if ($St.settings.noBots) {'off'} else {'on'})" }
if ($LatestText) {
    $Latest = $LatestText | ConvertFrom-Json
    if ($Latest.build -ne $St.build) { Write-Warning "Friends' latest build is $($Latest.build) but the server runs $($St.build): it is probably still switching over." }
}
if ($St.note) { "Note: $($St.note)" }
if ($St.events) { ""; "Recent server events:"; $St.events | ForEach-Object { "  " + ($_ -replace '^\[[^\]]*\]\[[^\]]*\]', '') } }
