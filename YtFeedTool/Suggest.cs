using System.Net.Http;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace YtFeedTool;

/// <summary>Trending keyword ideas from YouTube search autocomplete
/// (Google's public suggestion service - unofficial, no API key).</summary>
public static class Suggest
{
    static readonly HttpClient Http = new() { Timeout = TimeSpan.FromSeconds(10) };
    static readonly Regex Vietnamese = new("[àáạảãâầấậẩẫăằắặẳẵèéẹẻẽêềếệểễìíịỉĩòóọỏõôồốộổỗơờớợởỡùúụủũưừứựửữỳýỵỷỹđ]", RegexOptions.IgnoreCase);

    /// <summary>Uses the topic name and up to 6 of its keywords as seeds. Returns new ideas
    /// (not already in the topic), most often suggested first.</summary>
    public static async Task<List<string>> ForTopic(Topic t, int max = 30)
    {
        var seeds = new List<string> { t.Name };
        seeds.AddRange(t.Keywords.OrderBy(_ => Random.Shared.Next()).Take(6));
        seeds = seeds.Distinct(StringComparer.OrdinalIgnoreCase).ToList();

        var results = await Task.WhenAll(seeds.Select(Fetch));
        var existing = new HashSet<string>(t.Keywords, StringComparer.OrdinalIgnoreCase);
        existing.UnionWith(seeds); // the bare seed itself ("dota 2") is not a useful new keyword
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var score = new Dictionary<string, (int Count, int Order)>(StringComparer.OrdinalIgnoreCase);
        int order = 0;
        foreach (var list in results)
            foreach (var s in list)
            {
                var k = s.Trim();
                if (k.Length < 3 || existing.Contains(k)) continue;
                score[k] = score.TryGetValue(k, out var v) ? (v.Count + 1, v.Order) : (1, order++);
            }
        return score.OrderByDescending(kv => kv.Value.Count).ThenBy(kv => kv.Value.Order)
                    .Select(kv => kv.Key).Take(max).ToList();
    }

    static async Task<List<string>> Fetch(string query)
    {
        try
        {
            bool vi = Vietnamese.IsMatch(query);
            var url = "https://suggestqueries.google.com/complete/search?client=firefox&ds=yt&ie=utf-8&oe=utf-8" +
                      (vi ? "&hl=vi&gl=VN" : "&hl=en&gl=US") + "&q=" + Uri.EscapeDataString(query);
            var bytes = await Http.GetByteArrayAsync(url);
            using var doc = JsonDocument.Parse(Encoding.UTF8.GetString(bytes));
            return doc.RootElement[1].EnumerateArray().Select(e => e.GetString() ?? "").Where(s => s.Length > 0).ToList();
        }
        catch { return new List<string>(); }
    }
}

