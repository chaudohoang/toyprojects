namespace YtFeedTool;

static class Program
{
    [STAThread]
    static void Main()
    {
        ApplicationConfiguration.Initialize();
        Application.Run(new MainForm(FindConfig()));
    }

    // topics.json lives next to the exe, or one folder up (D:\yt-launcher\app\..\topics.json)
    static string FindConfig()
    {
        var dir = AppContext.BaseDirectory.TrimEnd('\\');
        foreach (var d in new[] { dir, Path.GetDirectoryName(dir) ?? dir })
        {
            var p = Path.Combine(d, "topics.json");
            if (File.Exists(p)) return p;
        }
        return @"D:\yt-launcher\topics.json";
    }
}
