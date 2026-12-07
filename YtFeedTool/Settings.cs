using System.Globalization;

namespace YtFeedTool;

/// <summary>key=value lines in settings.txt next to the exe (same format as Kit Helper), so the
/// whole tool lives in one portable folder. Only UI state lives here; keywords and accounts stay in topics.json.</summary>
sealed class Settings
{
    // Must stay ABOVE Current: static initialisers run in text order.
    public static readonly string Dir = Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory;
    static readonly string FilePath = Path.Combine(Dir, "settings.txt");

    // Versions before 2.1 kept it in %APPDATA%\YtFeedTool: moved here once, and that folder removed.
    static readonly string OldDir = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "YtFeedTool");

    public static Settings Current { get; } = Load();
    readonly Dictionary<string, string> values = new(StringComparer.OrdinalIgnoreCase);

    static Settings Load()
    {
        var s = new Settings();
        try
        {
            var oldFile = Path.Combine(OldDir, "settings.txt");
            if (File.Exists(oldFile))
            {
                if (!File.Exists(FilePath)) File.Copy(oldFile, FilePath);
                Directory.Delete(OldDir, true);
            }
            if (File.Exists(FilePath))
                foreach (var line in File.ReadAllLines(FilePath))
                {
                    int i = line.IndexOf('=');
                    if (i > 0) s.values[line[..i]] = line[(i + 1)..];
                }
        }
        catch { }
        return s;
    }

    public string Get(string key, string fallback = "") => values.TryGetValue(key, out var v) ? v : fallback;
    public void Set(string key, string value) => values[key] = value ?? "";
    public void Remove(string key) => values.Remove(key);

    public double? GetDouble(string key) =>
        double.TryParse(Get(key), NumberStyles.Float, CultureInfo.InvariantCulture, out double d) ? d : null;
    public void SetDouble(string key, double value) => Set(key, value.ToString(CultureInfo.InvariantCulture));
    public int GetInt(string key, int fallback) => int.TryParse(Get(key), out int i) ? i : fallback;

    public void Save()
    {
        try
        {
            Directory.CreateDirectory(Dir);
            File.WriteAllLines(FilePath, values.Select(kv => kv.Key + "=" + kv.Value));
        }
        catch { }
    }
}

/// <summary>Version and build time, from the informational version the build stamps in.</summary>
static class BuildInfo
{
    public static readonly string Version;
    public static readonly DateTime? Built;

    static BuildInfo()
    {
        var info = typeof(BuildInfo).Assembly
            .GetCustomAttributes(typeof(System.Reflection.AssemblyInformationalVersionAttribute), false)
            .OfType<System.Reflection.AssemblyInformationalVersionAttribute>().FirstOrDefault()?.InformationalVersion ?? "";
        int plus = info.IndexOf('+');
        Version = plus > 0 ? info[..plus] : info;
        if (plus > 0 && DateTime.TryParseExact(info[(plus + 1)..], "yyyyMMddHHmmss",
                CultureInfo.InvariantCulture, DateTimeStyles.None, out var t))
            Built = t;
    }

    public static string Text => "v" + Version + (Built is DateTime t ? $" · built {t:yyyy-MM-dd HH:mm}" : "");
}
