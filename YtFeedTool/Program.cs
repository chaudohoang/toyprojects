using System.Windows;

namespace YtFeedTool;

static class Program
{
    const string MutexName = @"Local\YtFeedTool.Running";
    const string ShowEventName = @"Local\YtFeedTool.Show";

    public static bool Exiting { get; private set; }
    static MainWindow? panel;

    [STAThread]
    static void Main()
    {
        // One app: a second launch shows the running one's panel and exits.
        var running = new Mutex(true, MutexName, out bool first);
        var show = new EventWaitHandle(false, EventResetMode.AutoReset, ShowEventName);
        if (!first) { show.Set(); return; }

        var app = new System.Windows.Application { ShutdownMode = ShutdownMode.OnExplicitShutdown };
        app.Resources.MergedDictionaries.Add(new Theme());

        panel = new MainWindow(FindConfig());
        var icon = new FloatingIconWindow(panel);
        panel.Anchor = icon;
        icon.Show();
        var tray = new TrayIcon(icon, panel);
        app.Exit += (s, e) => tray.Dispose();

        // "show" signals from later launches: also the way back for a lost icon.
        new Thread(() =>
        {
            while (show.WaitOne())
                app.Dispatcher.BeginInvoke(() => { if (!Exiting) { icon.KeepOnScreen(); panel.ShowNear(icon); } });
        }) { IsBackground = true }.Start();

        // First start: open the panel so it is clear where the tool went.
        if (Settings.Current.Get("IconLeft") == "")
            app.Dispatcher.BeginInvoke(() => panel.ShowNear(icon));

        app.Run();
        GC.KeepAlive(running);
    }

    public static void Exit()
    {
        Exiting = true;
        panel?.SaveState();
        System.Windows.Application.Current.Shutdown();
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
