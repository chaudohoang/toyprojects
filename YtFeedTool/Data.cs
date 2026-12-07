using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace YtFeedTool;

public class Topic
{
    public string Name = "";
    public List<string> Keywords = new();
}

public class Account
{
    public int Acc;
    public string Profile = "";
    public string Name = "";
    public string Space = "";   // Zen space uuid (survives renaming the space)
    public List<string> Topics = new();
    public override string ToString() => $"{Acc,2}   {Name}";
}

/// <summary>Reads and writes topics.json (shared with the PowerShell launchers).</summary>
public class AppConfig
{
    public string FilePath { get; }
    JsonObject root = new();
    public List<Topic> Topics { get; } = new();
    public List<Account> Accounts { get; } = new();

    public string ZenExe => (string?)root["zen"]?["exe"] ?? @"D:\PortableApps\ZenBrowserPortable\App\Zen\zen.exe";
    public string ZenProfile => (string?)root["zen"]?["profile"] ?? @"D:\PortableApps\ZenBrowserPortable\Data\profile";

    public AppConfig(string path) { FilePath = path; Load(); }

    public void Load()
    {
        root = JsonNode.Parse(File.ReadAllText(FilePath, Encoding.UTF8))!.AsObject();
        Topics.Clear(); Accounts.Clear();
        if (root["topics"] is JsonObject t)
            foreach (var kv in t)
                Topics.Add(new Topic { Name = kv.Key, Keywords = kv.Value!.AsArray().Select(x => (string)x!).ToList() });
        if (root["accounts"] is JsonArray a)
            foreach (var n in a)
                Accounts.Add(new Account
                {
                    Acc = (int)n!["acc"]!,
                    Profile = (string?)n["profile"] ?? "",
                    Name = (string)n["name"]!,
                    Space = (string?)n["space"] ?? "",
                    Topics = n["topics"]!.AsArray().Select(x => (string)x!).ToList(),
                });
    }

    public void Save()
    {
        var t = new JsonObject();
        foreach (var tp in Topics)
            t[tp.Name] = new JsonArray(tp.Keywords.Select(k => (JsonNode?)JsonValue.Create(k)).ToArray());
        var a = new JsonArray();
        foreach (var ac in Accounts)
            a.Add(new JsonObject
            {
                ["acc"] = ac.Acc,
                ["profile"] = ac.Profile,
                ["name"] = ac.Name,
                ["space"] = ac.Space,
                ["topics"] = new JsonArray(ac.Topics.Select(x => (JsonNode?)JsonValue.Create(x)).ToArray()),
            });
        root["topics"] = t;
        root["accounts"] = a;

        var bak = FilePath + ".bak";
        if (!File.Exists(bak)) File.Copy(FilePath, bak);
        var opts = new JsonSerializerOptions { WriteIndented = true, Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping };
        var tmp = FilePath + ".tmp";
        File.WriteAllText(tmp, root.ToJsonString(opts), new UTF8Encoding(false));
        File.Move(tmp, FilePath, true);
    }

    public Topic? GetTopic(string name) =>
        Topics.FirstOrDefault(x => x.Name.Equals(name, StringComparison.OrdinalIgnoreCase));

    public IEnumerable<Account> AccountsUsing(string topic) =>
        Accounts.Where(a => a.Topics.Contains(topic, StringComparer.OrdinalIgnoreCase));
}

public record PlannedAccount(Account Account, List<(string Topic, string Keyword)> Searches);

public static class Planner
{
    /// <summary>For each account: N random keywords from each of its topics.</summary>
    public static List<PlannedAccount> RandomPerTopic(AppConfig c, IEnumerable<Account> accounts, int perTopic) =>
        accounts.Select(a => new PlannedAccount(a, a.Topics
            .Select(c.GetTopic).Where(t => t != null)
            .SelectMany(t => t!.Keywords.OrderBy(_ => Random.Shared.Next()).Take(perTopic).Select(k => (t.Name, k)))
            .ToList())).ToList();

    /// <summary>Every keyword is used once: each topic's keywords are shuffled and dealt
    /// round-robin to the (selected) accounts that have that topic.</summary>
    public static List<PlannedAccount> SpreadAll(AppConfig c, IEnumerable<Account> accounts, int maxPerAccount)
    {
        var list = accounts.ToList();
        var map = list.ToDictionary(a => a.Acc, _ => new List<(string, string)>());
        foreach (var tp in c.Topics)
        {
            var holders = list.Where(a => a.Topics.Contains(tp.Name, StringComparer.OrdinalIgnoreCase))
                              .OrderBy(_ => Random.Shared.Next()).ToList();
            if (holders.Count == 0) continue;
            var kws = tp.Keywords.OrderBy(_ => Random.Shared.Next()).ToList();
            for (int i = 0; i < kws.Count; i++) map[holders[i % holders.Count].Acc].Add((tp.Name, kws[i]));
        }
        return list.Select(a => new PlannedAccount(a,
            map[a.Acc].OrderBy(_ => Random.Shared.Next()).Take(maxPerAccount).ToList())).ToList();
    }
}
