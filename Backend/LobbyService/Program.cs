using System.Text.Json.Nodes;
using SquadLobby;

// Squad Command lobby service (GDD §14.5). Run locally:  dotnet run --project Backend/LobbyService
// Settings: appsettings.json "Lobby"; override with --Lobby:Name=Value. Cloud Run sets PORT.
var builder = WebApplication.CreateBuilder(args);
if (Environment.GetEnvironmentVariable("PORT") is { Length: > 0 } port)
{
    builder.WebHost.UseUrls($"http://0.0.0.0:{port}");
}
builder.Services.Configure<LobbyOptions>(builder.Configuration.GetSection("Lobby"));
builder.Services.AddSingleton<ProfileStore>();
builder.Services.AddSingleton<LobbyHub>();
builder.Services.AddHostedService<MatchmakerTicker>();

var app = builder.Build();
app.UseWebSockets(new WebSocketOptions { KeepAliveInterval = TimeSpan.FromSeconds(15) });

app.MapGet("/", () => "Squad Command lobby service");

// Clients: one WebSocket for the whole session. ?name=<player name>&build=<build id>
app.Map("/ws", async (HttpContext ctx, LobbyHub hub) =>
{
    if (!ctx.WebSockets.IsWebSocketRequest)
    {
        ctx.Response.StatusCode = StatusCodes.Status400BadRequest;
        return;
    }
    var name = ctx.Request.Query["name"].ToString();
    var build = ctx.Request.Query["build"].ToString();
    using var socket = await ctx.WebSockets.AcceptWebSocketAsync();
    await hub.RunClientAsync(socket, name, build, ctx.RequestAborted);
});

// Dedicated servers (header X-Server-Key). See PROTOCOL.md.
var servers = app.MapGroup("/servers").AddEndpointFilter(async (ctx, next) =>
{
    var hub = ctx.HttpContext.RequestServices.GetRequiredService<LobbyHub>();
    return hub.CheckServerKey(ctx.HttpContext.Request.Headers["X-Server-Key"])
        ? await next(ctx)
        : Results.StatusCode(StatusCodes.Status403Forbidden);
});

servers.MapPost("/register", (HttpContext ctx, JsonObject body, LobbyHub hub) =>
{
    var port = (int?)body["port"] ?? 0;
    if (port <= 0) return Results.BadRequest("port");
    // The address players connect to: the server's own choice (-LobbyAddress=), else where its request came from.
    var address = (string?)body["address"];
    if (string.IsNullOrWhiteSpace(address))
    {
        var remote = ctx.Connection.RemoteIpAddress;
        address = remote == null ? "127.0.0.1" : (remote.IsIPv4MappedToIPv6 ? remote.MapToIPv4() : remote).ToString();
        if (address == "::1") address = "127.0.0.1";
    }
    return Results.Json(hub.RegisterServer(address, port, (string?)body["build"] ?? ""));
});

servers.MapPost("/heartbeat", (JsonObject body, LobbyHub hub) =>
    hub.Heartbeat((string?)body["server"] ?? "") is { } reply ? Results.Json(reply) : Results.NotFound());

servers.MapPost("/ready", (JsonObject body, LobbyHub hub) =>
    hub.ServerReady((string?)body["server"] ?? "", (string?)body["match"] ?? "") ? Results.Ok() : Results.Conflict());

servers.MapPost("/finished", (JsonObject body, LobbyHub hub) =>
    hub.ServerFinished((string?)body["server"] ?? "", (string?)body["match"] ?? "") ? Results.Ok() : Results.Conflict());

servers.MapGet("/state", (LobbyHub hub) => Results.Json(hub.DebugState()));

app.Run();

sealed class MatchmakerTicker(LobbyHub hub, ILogger<MatchmakerTicker> log) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken ct)
    {
        using var timer = new PeriodicTimer(TimeSpan.FromSeconds(1));
        while (await timer.WaitForNextTickAsync(ct))
        {
            try { hub.Tick(); }
            catch (Exception e) { log.LogError(e, "Matchmaker tick failed"); }
        }
    }
}
