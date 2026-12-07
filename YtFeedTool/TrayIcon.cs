using System.Drawing;
using System.Windows.Forms;

namespace YtFeedTool;

/// <summary>Notification-area icon: the way back to the orb when it sits somewhere hard to reach.
///   click                  show / hide the panel
///   Bring icon back here   orb to its default spot on the main screen</summary>
sealed class TrayIcon : IDisposable
{
    readonly NotifyIcon tray;

    public TrayIcon(FloatingIconWindow orb, MainWindow panel)
    {
        var menu = new ContextMenuStrip();
        menu.Items.Add("Show panel", null, (s, e) => panel.ShowNear(orb)).Font = new Font(menu.Font, FontStyle.Bold);
        menu.Items.Add("Bring icon back here", null, (s, e) => orb.MoveToMainScreen());
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("Exit YouTube Feed Tool", null, (s, e) => Program.Exit());

        Icon? icon = null;
        try { icon = Icon.ExtractAssociatedIcon(Environment.ProcessPath!); } catch { }
        tray = new NotifyIcon
        {
            Icon = icon ?? SystemIcons.Application,
            Text = "YouTube Feed Tool " + BuildInfo.Version,
            ContextMenuStrip = menu,
            Visible = true,
        };
        tray.MouseClick += (s, e) => { if (e.Button == MouseButtons.Left) panel.Toggle(); };
    }

    // Without this the icon lingers in the tray until the mouse passes over it.
    public void Dispose()
    {
        tray.Visible = false;
        tray.Dispose();
    }
}
