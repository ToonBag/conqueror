<#
.SYNOPSIS
  Runs the lobby locally the way it runs live (GDD §3, §14.5): the lobby service, one matchmade dedicated server
  (-Lobby=...) and N clients that start on the main menu signed in as Alpha, Bravo, ... Clients queue from the menu;
  the service hands the match to the server, which loads the map and admits only the ticketed players.

  Uses the editor binary in -server / -game mode and the DLLs on disk (build with UBT first; Live Coding only patches
  the open editor). Needs the .NET 9 SDK for the service (dotnet on PATH).

.EXAMPLE
  ./Scripts/LocalLobby.ps1                          # service + server + 2 clients (Opens starts with 1 a side after 5 s)
  ./Scripts/LocalLobby.ps1 -Clients 3 -Servers 2    # more clients, two servers
  ./Scripts/LocalLobby.ps1 -ClientAuto @("wait; wait; wait; wait; invite Bravo", "accept")   # scripted lobby steps per client
  ./Scripts/LocalLobby.ps1 -ServerArgs "-ini:Engine:[ConsoleVariables]:squad.MatchTime=60"
  ./Scripts/LocalLobby.ps1 -Stop                    # close everything this script started

  Logs: Saved/Logs/Lobby_Service.log, Lobby_Server1.log, Lobby_Client1.log, ...  Service state: http://127.0.0.1:7350/servers/state
  (header X-Server-Key: dev). Profiles: Saved/Lobby/profiles.json.
#>
param(
    [int]$Clients = 2,
    [int]$Servers = 1,
    [int]$Port = 17777,
    [int]$LobbyPort = 7350,
    [string[]]$Names = @("Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot"),
    [string[]]$ClientAuto = @(),     # -LobbyAuto commands per client (index = client number - 1)
    [string[]]$ServiceArgs = @("--Lobby:OpensMinPerSide=1", "--Lobby:OpensFillSeconds=5"),
    [string[]]$ServerArgs = @(),
    [string[]]$ExtraClientArgs = @(),
    [switch]$NoService,              # use a lobby service that is already running
    [switch]$Stop,
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8"
)

$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$Project = Join-Path $Root "Unreal.uproject"
$Editor = Join-Path $EngineRoot "Engine\Binaries\Win64\UnrealEditor.exe"
$PidFile = Join-Path $Root "Saved\LocalLobby.pids"
$Logs = Join-Path $Root "Saved\Logs"

if ($Stop) {
    if (Test-Path $PidFile) {
        foreach ($id in Get-Content $PidFile) {
            try { Stop-Process -Id ([int]$id) -ErrorAction Stop; "Stopped $id" } catch { }
        }
        Remove-Item $PidFile
    } else { "Nothing to stop." }
    return
}

if (-not (Test-Path $Editor)) { throw "UnrealEditor.exe not found at $Editor (pass -EngineRoot)." }
New-Item -ItemType Directory -Force $Logs | Out-Null
$started = @()
$lobbyHttp = "http://127.0.0.1:$LobbyPort"

if (-not $NoService) {
    $svcDir = Join-Path $Root "Backend\LobbyService"
    & dotnet build $svcDir -nologo -v q | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "Lobby service build failed." }
    $dll = Join-Path $svcDir "bin\Debug\net9.0\LobbyService.dll"
    $data = Join-Path $Root "Saved\Lobby"
    $svcLog = Join-Path $Logs "Lobby_Service.log"
    $svc = Start-Process dotnet -PassThru -WindowStyle Hidden -WorkingDirectory $svcDir `
        -RedirectStandardOutput $svcLog -RedirectStandardError (Join-Path $Logs "Lobby_Service.err.log") `
        -ArgumentList (@("`"$dll`"", "--Urls=$lobbyHttp", "--Lobby:DataDir=`"$data`"") + $ServiceArgs)
    $started += $svc.Id
    "Service pid $($svc.Id)  $lobbyHttp  (log $svcLog)"
    Start-Sleep -Seconds 2
}

for ($s = 1; $s -le $Servers; $s++) {
    $p = $Port + $s - 1
    $server = Start-Process $Editor -PassThru -ArgumentList (@("`"$Project`"", "/Game/Maps/Farmstead", "-server", "-port=$p",
        "-Lobby=$lobbyHttp", "-log", "-unattended", "-nosplash", "-abslog=`"$(Join-Path $Logs "Lobby_Server$s.log")`"") + $ServerArgs)
    $started += $server.Id
    "Server$s pid $($server.Id)  port $p"
}

Start-Sleep -Seconds 4
for ($i = 1; $i -le $Clients; $i++) {
    $x = 40 + (($i - 1) % 2) * 980
    $y = 60 + [math]::Floor(($i - 1) / 2) * 580
    $name = $Names[($i - 1) % $Names.Count]
    $clientArgs = @("`"$Project`"", "-game", "-windowed", "-ResX=960", "-ResY=540", "-WinX=$x", "-WinY=$y",
        "-Lobby=ws://127.0.0.1:$LobbyPort", "-PlayerName=$name", "-log", "-nosplash",
        "-abslog=`"$(Join-Path $Logs "Lobby_Client$i.log")`"")
    if ($ClientAuto.Count -ge $i -and $ClientAuto[$i - 1]) { $clientArgs += "-LobbyAuto=`"$($ClientAuto[$i - 1])`"" }
    $clientArgs += $ExtraClientArgs
    $client = Start-Process $Editor -PassThru -ArgumentList $clientArgs
    $started += $client.Id
    "Client$i pid $($client.Id)  $name"
}

$started | Set-Content $PidFile
"Stop everything with: ./Scripts/LocalLobby.ps1 -Stop"
