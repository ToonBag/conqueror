using System.Text.Json;
using Microsoft.Extensions.Options;

namespace SquadLobby;

public sealed class Profile
{
    public string Id { get; set; } = "";
    public string Name { get; set; } = "";
    /// <summary>New players start at 100 (GDD §12.1). Changed only by the post-match ELO service (§14.4, M4).</summary>
    public int Elo { get; set; } = 100;
    public DateTime Created { get; set; }
}

/// <summary>Player profiles in one JSON file (Cloud Spanner later, GDD §14.3). Callers hold the hub's lock.</summary>
public sealed class ProfileStore
{
    readonly string _path;
    readonly Dictionary<string, Profile> _byName = new(StringComparer.OrdinalIgnoreCase);
    readonly ILogger<ProfileStore> _log;

    public ProfileStore(IOptions<LobbyOptions> options, ILogger<ProfileStore> log)
    {
        _log = log;
        var dir = Path.GetFullPath(options.Value.DataDir);
        Directory.CreateDirectory(dir);
        _path = Path.Combine(dir, "profiles.json");
        if (File.Exists(_path))
        {
            foreach (var p in JsonSerializer.Deserialize<List<Profile>>(File.ReadAllText(_path)) ?? [])
            {
                _byName[p.Name] = p;
            }
        }
        _log.LogInformation("Profiles: {Count} in {Path}", _byName.Count, _path);
    }

    public Profile GetOrCreate(string name)
    {
        if (_byName.TryGetValue(name, out var existing)) return existing;
        var profile = new Profile { Id = Guid.NewGuid().ToString("N")[..12], Name = name, Created = DateTime.UtcNow };
        _byName[name] = profile;
        Save();
        _log.LogInformation("New profile {Name} ({Id})", name, profile.Id);
        return profile;
    }

    void Save()
    {
        var tmp = _path + ".tmp";
        File.WriteAllText(tmp, JsonSerializer.Serialize(_byName.Values.ToList(), new JsonSerializerOptions { WriteIndented = true }));
        File.Move(tmp, _path, overwrite: true);
    }
}
