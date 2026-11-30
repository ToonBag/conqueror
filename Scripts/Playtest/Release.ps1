<#
.SYNOPSIS
  Publishes a playtest build to the cloud server in one go (see Docs/Playtest.md, "Cloud server"):
    1. builds the editor target (the server runs it) and packages the client, both stamped with one build ID,
    2. uploads the server's files (only what changed; the engine only the first time or after an engine update)
       and the lobby service, and tells the VM to switch to the new build (it restarts within ~15 s, ending any
       match),
    3. uploads the client zip and latest.json, so friends' Join.bat downloads the new build before starting the
       game on the main menu, signed in to the VM's lobby (GDD 3, 14.5).

  The VM runs the lobby service (TCP lobbyPort, default 7350) and one matchmade dedicated server: players party
  up and queue from the main menu, and the lobby sends each match to the server. Playtest matchmaking starts an
  Opens match with one player a side after 15 s (-OpensMinPerSide / -OpensFillSeconds; kept for later releases).

  Needs Scripts/Playtest/cloud.json from CloudSetup.ps1, and the editor closed (Live Coding blocks the build).

.EXAMPLE
  ./Scripts/Playtest/Release.ps1
  ./Scripts/Playtest/Release.ps1 -Players 4 -SquadsPerTeam 2     # also change the server settings (kept for later releases)
#>
param(
    [int]$Players = 0,            # 0: keep the server's setting (2 the first time)
    [int]$SquadsPerTeam = 0,      # 0: keep (1 the first time)
    [switch]$SkipBuild,           # the editor target is already built
    [switch]$ForceEngine,         # upload the engine again even if the server has this version
    [int]$OpensMinPerSide = 0,    # 0: keep the server's setting (1 the first time)
    [int]$OpensFillSeconds = 0,   # 0: keep (15 the first time)
    [string]$Config = "",         # another cloud.json (tests)
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8"
)

. (Join-Path $PSScriptRoot "CloudCommon.ps1")
$ErrorActionPreference = "Stop"
$Root = Get-PlaytestRoot
$Cfg = Read-CloudConfig $Config
$Started = Get-Date

$BuildId = Get-BuildId $Root
if ($BuildId -like "*-dirty") { Write-Warning "Source, Content or Config have uncommitted changes; the build ID ends in -dirty. Commit first if you want builds you can trace back." }
# Without a reserved IP the address changes at every VM start; use the current one if the VM is up.
# (CloudServer.ps1 -Start writes the new address into latest.json, which friends' Join.bat reads.)
if (Test-IsGcs $Cfg.serverBucket) { Set-ServerAddress $Cfg (Get-VmAddress $Cfg) $Config }
"Releasing build $BuildId to $($Cfg.ip):$($Cfg.port)"

# 1. Server code, then the client.
if (-not $SkipBuild) {
    "Building the editor target (the server)..."
    & (Join-Path $EngineRoot "Engine\Build\BatchFiles\Build.bat") UnrealEditor Win64 Development "-Project=$(Join-Path $Root 'Unreal.uproject')" -WaitMutex
    if ($LASTEXITCODE -ne 0) { throw "The editor build failed (exit $LASTEXITCODE). Close the editor (Live Coding blocks the build) and try again." }
}
$UpdateUrl = "$($Cfg.clientBaseUrl)/latest.json"
$LobbyPort = if ($Cfg.PSObject.Properties["lobbyPort"] -and $Cfg.lobbyPort) { [int]$Cfg.lobbyPort } else { 7350 }
& (Join-Path $PSScriptRoot "PackageClient.ps1") -HostAddress $Cfg.ip -Port $Cfg.port -LobbyPort $LobbyPort -BuildId $BuildId -UpdateUrl $UpdateUrl -EngineRoot $EngineRoot
if ($LASTEXITCODE -ne 0) { throw "Packaging the client failed." }
$Last = Get-Content (Join-Path $Root "Playtest\last-build.json") -Raw | ConvertFrom-Json
if ($Last.build -ne $BuildId) { throw "Packaging did not produce build $BuildId." }

# 2. Server files.
$Stage = Join-Path $Root "Saved\CloudStage"
$EngineMarker = Get-EngineMarker $EngineRoot
$RemoteMarker = Read-BucketText (Join-BucketPath $Cfg.serverBucket "server/engine.marker")
if ($ForceEngine -or ($RemoteMarker -as [string]).Trim() -ne $EngineMarker) {
    "Uploading the engine $EngineMarker for the server (~15 GB; only needed once per engine version)..."
    Copy-EngineForServer $EngineRoot (Join-Path $Stage "engine")
    Sync-Folder (Join-Path $Stage "engine") (Join-BucketPath $Cfg.serverBucket "server/engine")
    Write-BucketText $EngineMarker (Join-BucketPath $Cfg.serverBucket "server/engine.marker")
}
"Uploading the server's project files..."
Copy-ProjectForServer $Root (Join-Path $Stage "project")
Sync-Folder (Join-Path $Stage "project") (Join-BucketPath $Cfg.serverBucket "server/project")
"Publishing the lobby service (self-contained, no .NET needed on the VM)..."
$LobbyStage = Join-Path $Stage "lobby"
if (Test-Path $LobbyStage) { Remove-Item $LobbyStage -Recurse -Force }
& dotnet publish (Join-Path $Root "Backend\LobbyService") -c Release -r win-x64 --self-contained true -o $LobbyStage -nologo -v q
if ($LASTEXITCODE -ne 0) { throw "Publishing the lobby service failed (needs the .NET 9 SDK)." }
Sync-Folder $LobbyStage (Join-BucketPath $Cfg.serverBucket "server/lobby")
# The VM fetches its agent only at boot, so a running VM is restarted below when the agent changed.
$AgentChanged = $false
foreach ($f in (Join-Path $PSScriptRoot "Cloud\VmAgent.ps1"), (Join-Path $PSScriptRoot "CloudCommon.ps1")) {
    $Dest = Join-BucketPath $Cfg.serverBucket "agent/$(Split-Path $f -Leaf)"
    $Remote = Read-BucketText $Dest
    if (-not $Remote -or ($Remote -replace "`r", "").Trim() -ne ((Get-Content $f -Raw) -replace "`r", "").Trim()) { $AgentChanged = $true }
    Write-BucketFile $f $Dest
}

# 3. Client zip.
"Uploading the client ($($Last.sizeMB) MB)..."
$ZipName = Split-Path $Last.zip -Leaf
Write-BucketFile $Last.zip (Join-BucketPath $Cfg.clientBucket "builds/$ZipName") -Public

# Switch the server and the clients over together: server.json (the VM picks it up), then latest.json.
$Old = Read-BucketText (Join-BucketPath $Cfg.serverBucket "server.json")
$Settings = if ($Old) { $Old | ConvertFrom-Json } else { [pscustomobject]@{ players = 2; squadsPerTeam = 1; noBots = $false; restartAfterMatch = 30 } }
if ($Players -gt 0) { $Settings.players = $Players }
if ($SquadsPerTeam -gt 0) { $Settings.squadsPerTeam = $SquadsPerTeam }
# The lobby on the VM: the server key is made once and kept (only the VM and this PC can read server.json).
$OldLobby = if ($Settings.PSObject.Properties["lobby"] -and $Settings.lobby) { $Settings.lobby } else { $null }
$Lobby = [ordered]@{
    port = $LobbyPort
    key = if ($OldLobby -and $OldLobby.key) { $OldLobby.key } else { -join ((1..32) | ForEach-Object { '{0:x}' -f (Get-Random -Maximum 16) }) }
    opensMinPerSide = if ($OpensMinPerSide -gt 0) { $OpensMinPerSide } elseif ($OldLobby) { [int]$OldLobby.opensMinPerSide } else { 1 }
    opensFillSeconds = if ($OpensFillSeconds -gt 0) { $OpensFillSeconds } elseif ($OldLobby) { [int]$OldLobby.opensFillSeconds } else { 15 }
}
$ServerCfg = [ordered]@{
    build = $BuildId; engine = $EngineMarker; map = "/Game/Maps/Farmstead"; port = $Cfg.port
    players = $Settings.players; squadsPerTeam = $Settings.squadsPerTeam; noBots = [bool]$Settings.noBots
    restartAfterMatch = $Settings.restartAfterMatch
    idleStopMinutes = if ($Settings.PSObject.Properties["idleStopMinutes"]) { [int]$Settings.idleStopMinutes } else { 45 }
    lobby = $Lobby
}
Write-BucketText ($ServerCfg | ConvertTo-Json -Depth 4) (Join-BucketPath $Cfg.serverBucket "server.json")
$Latest = [ordered]@{ build = $BuildId; url = "$($Cfg.clientBaseUrl)/builds/$ZipName"; sizeMB = $Last.sizeMB; host = $Cfg.ip; port = $Cfg.port; lobbyPort = $LobbyPort }
Write-BucketText ($Latest | ConvertTo-Json) (Join-BucketPath $Cfg.clientBucket "latest.json") -Public -NoCache

$Minutes = [math]::Round(((Get-Date) - $Started).TotalMinutes, 1)
""
"Released $BuildId in $Minutes min."
"The server switches to it within a minute (after an engine upload, the VM first downloads ~15 GB: allow 10-20 min)."
"Friends: run Join.bat; it updates itself. New friends: send them $($Last.zip) or $($Latest.url)"
if (Test-IsGcs $Cfg.serverBucket) {
    $VmStatus = (Invoke-Gcloud compute instances describe $Cfg.vm "--zone=$($Cfg.zone)" --format="value(status)" "--project=$($Cfg.project)").Trim()
    if ($VmStatus -ne "RUNNING") { Write-Warning "The VM is $VmStatus. Start it with ./Scripts/Playtest/CloudServer.ps1 -Start" }
    elseif ($AgentChanged) {
        "The VM agent changed: restarting the VM so it loads the new one (back in ~2 minutes, same address)..."
        Invoke-Gcloud compute instances reset $Cfg.vm "--zone=$($Cfg.zone)" "--project=$($Cfg.project)" --quiet | Out-Null
    }
}
"Check it with ./Scripts/Playtest/CloudServer.ps1"
