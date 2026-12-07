using System.Diagnostics;
using System.Management;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

namespace YtFeedTool;

/// <summary>Firefox/Zen ".jsonlz4" files: "mozLz40\0" + uint32 size + LZ4 block.</summary>
public static class MozLz4
{
    static readonly byte[] Magic = Encoding.ASCII.GetBytes("mozLz40\0");

    public static string Decode(string path)
    {
        byte[] f;
        using (var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
        { f = new byte[fs.Length]; fs.ReadExactly(f); }
        for (int i = 0; i < 8; i++) if (f[i] != Magic[i]) throw new InvalidDataException("Not a mozLz4 file: " + path);
        int size = BitConverter.ToInt32(f, 8); var o = new byte[size]; int ip = 12, op = 0;
        while (ip < f.Length)
        {
            int tok = f[ip++]; int lit = tok >> 4;
            if (lit == 15) { int b; do { b = f[ip++]; lit += b; } while (b == 255); }
            Buffer.BlockCopy(f, ip, o, op, lit); ip += lit; op += lit;
            if (ip >= f.Length) break;
            int off = f[ip] | (f[ip + 1] << 8); ip += 2;
            int ml = tok & 15; if (ml == 15) { int b; do { b = f[ip++]; ml += b; } while (b == 255); }
            ml += 4;
            for (int i = 0; i < ml; i++) { o[op] = o[op - off]; op++; }
        }
        return Encoding.UTF8.GetString(o, 0, op);
    }

    /// <summary>Writes a literal-only LZ4 block (valid, uncompressed) - fine for small files.</summary>
    public static void Encode(string path, string text)
    {
        var d = Encoding.UTF8.GetBytes(text);
        using var ms = new MemoryStream();
        ms.Write(Magic); ms.Write(BitConverter.GetBytes(d.Length));
        if (d.Length < 15) ms.WriteByte((byte)(d.Length << 4));
        else { ms.WriteByte(0xF0); int r = d.Length - 15; while (r >= 255) { ms.WriteByte(255); r -= 255; } ms.WriteByte((byte)r); }
        ms.Write(d);
        File.WriteAllBytes(path, ms.ToArray());
    }
}

public record ZenSpace(string Uuid, string Name, int ContainerTabId);

public enum ZenState { NotRunning, RunningNoRemote, RunningOk }

public static class Zen
{
    static readonly Regex OurRoute = new(@"^zacc=a\d+x$");
    static readonly Regex ActiveRx = new(@"user_pref\(""zen\.workspaces\.active"",\s*""(\{[^}]+\})""\)");

    public static string Marker(int acc) => $"zacc=a{acc:D2}x";
    public static string SearchUrl(string keyword, int acc) =>
        "https://www.youtube.com/results?search_query=" + Uri.EscapeDataString(keyword) + "&" + Marker(acc);
    public static string HomeUrl(int acc) => "https://www.youtube.com/?" + Marker(acc);

    // ---------- spaces / routing ----------

    public static List<ZenSpace> ReadSpaces(string profile)
    {
        var j = JsonNode.Parse(MozLz4.Decode(Path.Combine(profile, "zen-sessions.jsonlz4")))!;
        return j["spaces"]!.AsArray()
            .Select(s => new ZenSpace((string)s!["uuid"]!, (string?)s["name"] ?? "", (int?)s["containerTabId"] ?? 0))
            .ToList();
    }

    public static string? GetActiveSpace(string profile)
    {
        try
        {
            using var fs = new FileStream(Path.Combine(profile, "prefs.js"), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            using var sr = new StreamReader(fs);
            var m = ActiveRx.Match(sr.ReadToEnd());
            return m.Success ? m.Groups[1].Value : null;
        }
        catch { return null; }
    }

    public static int RoutingRuleCount(string profile)
    {
        var p = Path.Combine(profile, "zen-space-routing.jsonlz4");
        if (!File.Exists(p)) return 0;
        var j = JsonNode.Parse(MozLz4.Decode(p));
        return j?["routes"]?.AsArray().Count(r => OurRoute.IsMatch((string?)r?["reference"] ?? "")) ?? 0;
    }

    static ZenSpace? Match(List<ZenSpace> spaces, Account a) =>
        spaces.FirstOrDefault(s => a.Space.Length > 0 && s.Uuid == a.Space)
        ?? spaces.FirstOrDefault(s => s.Name.Equals(a.Name, StringComparison.OrdinalIgnoreCase));

    /// <summary>True when there is exactly one rule per account, pointing at that account's space.</summary>
    public static bool RoutingUpToDate(string profile, IEnumerable<Account> accounts)
    {
        var p = Path.Combine(profile, "zen-space-routing.jsonlz4");
        if (!File.Exists(p)) return false;
        var ours = (JsonNode.Parse(MozLz4.Decode(p))?["routes"]?.AsArray() ?? new JsonArray())
            .Where(r => OurRoute.IsMatch((string?)r?["reference"] ?? ""))
            .Select(r => ((string)r!["reference"]!, (string?)r["openIn"] ?? "")).ToList();
        var want = accounts.Where(a => a.Space.Length > 0).Select(a => (Marker(a.Acc), a.Space)).ToList();
        return ours.Count == want.Count && want.All(ours.Contains);
    }

    /// <summary>Adds one "URL contains zacc=aNNx -> account's space" rule per account. Zen must be closed.</summary>
    public static (int Added, List<string> Missing) WriteRouting(string profile, IEnumerable<Account> accounts)
    {
        var spaces = ReadSpaces(profile);
        var p = Path.Combine(profile, "zen-space-routing.jsonlz4");
        var data = File.Exists(p) ? JsonNode.Parse(MozLz4.Decode(p))!.AsObject()
                                  : new JsonObject { ["defaultRouteExternal"] = "most-recent-space" };
        var routes = new JsonArray();
        if (data["routes"] is JsonArray old)
            foreach (var r in old)
                if (!OurRoute.IsMatch((string?)r?["reference"] ?? "")) routes.Add(r!.DeepClone());

        var missing = new List<string>(); int added = 0;
        foreach (var a in accounts)
        {
            var sp = Match(spaces, a);
            if (sp == null) { missing.Add(a.Name); continue; }
            routes.Add(new JsonObject
            {
                ["id"] = Guid.NewGuid().ToString(),
                ["reference"] = Marker(a.Acc),
                ["openIn"] = sp.Uuid,
                ["matchType"] = "contains",
            });
            added++;
        }
        data["routes"] = routes;
        if (!data.ContainsKey("defaultRouteExternal")) data["defaultRouteExternal"] = "most-recent-space";
        if (File.Exists(p) && !File.Exists(p + ".bak")) File.Copy(p, p + ".bak");
        MozLz4.Encode(p, data.ToJsonString());
        return (added, missing);
    }

    // ---------- process ----------

    public static ZenState GetState()
    {
        try
        {
            using var s = new ManagementObjectSearcher("SELECT CommandLine FROM Win32_Process WHERE Name='zen.exe'");
            bool any = false, noRemote = false;
            foreach (ManagementObject o in s.Get())
            {
                var cl = o["CommandLine"] as string ?? "";
                if (cl.Contains("-contentproc")) continue;
                any = true;
                if (cl.Contains("-no-remote")) noRemote = true;
            }
            return !any ? ZenState.NotRunning : noRemote ? ZenState.RunningNoRemote : ZenState.RunningOk;
        }
        catch
        {
            return Process.GetProcessesByName("zen").Length > 0 ? ZenState.RunningOk : ZenState.NotRunning;
        }
    }

    /// <summary>Starts Zen WITHOUT -no-remote, so it accepts tabs sent from this tool.</summary>
    public static void Start(string exe, string profile) => Run(exe, profile, Array.Empty<string>());

    public static void OpenTabs(string exe, string profile, IEnumerable<string> urls) => Run(exe, profile, urls);

    static void Run(string exe, string profile, IEnumerable<string> urls)
    {
        var psi = new ProcessStartInfo(exe) { UseShellExecute = false };
        psi.ArgumentList.Add("-profile");
        psi.ArgumentList.Add(profile);
        foreach (var u in urls) { psi.ArgumentList.Add("-new-tab"); psi.ArgumentList.Add(u); }
        Process.Start(psi)?.Dispose();
    }

    // ---------- switching spaces (Ctrl+Alt+Right / Left = Zen's next / previous space) ----------

    public static int KeyGapMs = 180;

    public static async Task<bool> SwitchTo(string profile, List<ZenSpace> spaces, string targetUuid)
    {
        int n = spaces.Count, t = spaces.FindIndex(s => s.Uuid == targetUuid);
        if (t < 0) return false;
        var h = FindMainWindow();
        if (h == IntPtr.Zero) return false;
        if (IsIconic(h)) ShowWindow(h, 9);
        SetForegroundWindow(h);
        await Task.Delay(150);

        for (int round = 0; round < 6; round++)
        {
            var act = GetActiveSpace(profile);
            if (act == targetUuid) return true;
            int a = spaces.FindIndex(s => s.Uuid == act);
            if (a < 0) a = 0;
            int fwd = (t - a + n) % n, back = n - fwd;
            bool right = fwd <= back;
            int steps = right ? fwd : back;

            SetForegroundWindow(h);
            for (int i = 0; i < steps; i++) { CtrlAlt(right ? (byte)0x27 : (byte)0x25); await Task.Delay(KeyGapMs); }

            var sw = Stopwatch.StartNew();
            string? last = act;
            while (sw.ElapsedMilliseconds < 2500)
            {
                await Task.Delay(150);
                var now = GetActiveSpace(profile);
                if (now == targetUuid) return true;
                if (now != last) { last = now; sw.Restart(); } // still moving
            }
        }
        return GetActiveSpace(profile) == targetUuid;
    }

    public static IntPtr FindMainWindow()
    {
        var pids = Process.GetProcessesByName("zen").Select(p => (uint)p.Id).ToHashSet();
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, _) =>
        {
            GetWindowThreadProcessId(h, out var pid);
            if (pids.Contains(pid) && IsWindowVisible(h) && GetWindowTextLength(h) > 0)
            {
                var sb = new StringBuilder(256);
                GetClassName(h, sb, 256);
                if (sb.ToString() == "MozillaWindowClass") { found = h; return false; }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }

    // ---------- closing tabs ----------
    // Zen must be closed: it rewrites its session files on exit. Pinned tabs, Essentials and each
    // space's empty placeholder tab are kept; every other tab in the chosen spaces is removed.

    static readonly string[] SessionFiles =
    {
        "zen-sessions.jsonlz4",
        "sessionstore.jsonlz4",
        @"sessionstore-backups\recovery.jsonlz4",
        @"sessionstore-backups\recovery.baklz4",
    };

    /// <summary>Asks every Zen window to close (like clicking ✕) and waits for Zen to exit.</summary>
    public static bool Quit(int timeoutMs)
    {
        var sw = Stopwatch.StartNew();
        IntPtr last = IntPtr.Zero;
        while (sw.ElapsedMilliseconds < timeoutMs)
        {
            if (Process.GetProcessesByName("zen").Length == 0) return true;
            var h = FindMainWindow();   // once per window: a "close tabs?" prompt must not be hit again
            if (h != IntPtr.Zero && h != last) { PostMessage(h, 0x0010 /* WM_CLOSE */, IntPtr.Zero, IntPtr.Zero); last = h; }
            Thread.Sleep(700);
        }
        return Process.GetProcessesByName("zen").Length == 0;
    }

    static bool Flag(JsonNode t, string name) =>
        t[name] is JsonValue v && v.TryGetValue(out bool b) && b;

    static bool Closable(JsonNode? t, Func<string?, bool> inSpace) =>
        t != null && !Flag(t, "pinned") && !Flag(t, "zenEssential") && !Flag(t, "zenIsEmpty")
        && inSpace(t["zenWorkspace"] is JsonValue w && w.TryGetValue(out string? s) ? s : null);

    static int RemoveFrom(JsonArray tabs, Func<string?, bool> inSpace)
    {
        int n = 0;
        for (int i = tabs.Count - 1; i >= 0; i--)
            if (Closable(tabs[i], inSpace)) { tabs.RemoveAt(i); n++; }
        return n;
    }

    /// <summary>Removes the closable tabs of the matching spaces from Zen's session files (Zen must be closed).
    /// Backs the files up to "yt-tool-backup" in the profile first. Returns how many tabs were removed.</summary>
    public static int CloseTabs(string profile, Func<string?, bool> inSpace)
    {
        var backup = Path.Combine(profile, "yt-tool-backup");
        Directory.CreateDirectory(backup);
        int closed = 0;
        foreach (var rel in SessionFiles)
        {
            var path = Path.Combine(profile, rel);
            if (!File.Exists(path)) continue;
            var root = JsonNode.Parse(MozLz4.Decode(path))!;
            int n = 0;

            if (root["tabs"] is JsonArray zenTabs) n += RemoveFrom(zenTabs, inSpace);
            if (root["windows"] is JsonArray windows)
                foreach (var w in windows)
                {
                    if (w?["tabs"] is not JsonArray tabs) continue;
                    int sel = w["selected"] is JsonValue sv && sv.TryGetValue(out int si) ? si : 1;
                    var selTab = sel >= 1 && sel <= tabs.Count ? tabs[sel - 1] : null;
                    n += RemoveFrom(tabs, inSpace);
                    int keep = selTab == null ? -1 : tabs.IndexOf(selTab);
                    w["selected"] = keep >= 0 ? keep + 1 : Math.Min(1, tabs.Count);
                }
            if (n == 0) continue;

            File.Copy(path, Path.Combine(backup, Path.GetFileName(path)), true);
            MozLz4.Encode(path, root.ToJsonString(new System.Text.Json.JsonSerializerOptions
            { Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping }));
            closed = Math.Max(closed, n);
        }
        return closed;
    }

    static void CtrlAlt(byte vk)
    {
        keybd_event(0x11, 0, 0, UIntPtr.Zero);          // Ctrl down
        keybd_event(0x12, 0, 0, UIntPtr.Zero);          // Alt down
        keybd_event(vk, 0, 1, UIntPtr.Zero);            // arrow down (extended key)
        keybd_event(vk, 0, 1 | 2, UIntPtr.Zero);        // arrow up
        keybd_event(0x12, 0, 2, UIntPtr.Zero);          // Alt up
        keybd_event(0x11, 0, 2, UIntPtr.Zero);          // Ctrl up
    }

    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern int GetWindowTextLength(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int n);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
}
