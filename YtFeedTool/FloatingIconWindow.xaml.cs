using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Threading;

namespace YtFeedTool;

/// <summary>The always-on-top round icon, same behaviour as Kit Helper's K:
///   click  show / hide the panel     drag  move (remembered)
///   right-click  switch space / push / sync without opening the panel</summary>
public partial class FloatingIconWindow : Window
{
    readonly MainWindow panel;
    readonly DispatcherTimer toastTimer = new() { Interval = TimeSpan.FromSeconds(4) };

    public FloatingIconWindow(MainWindow panel)
    {
        InitializeComponent();
        this.panel = panel;

        var s = Settings.Current;
        if (s.GetDouble("IconLeft") is double l && s.GetDouble("IconTop") is double t && IsOnScreen(l, t))
        {
            Left = l;
            Top = t;
        }
        else
            MoveToDefault();

        SourceInitialized += (_, _) => KeepOnScreen();
        // The taskbar is topmost too and would bury an icon sitting on it: see TaskbarZ.
        TaskbarZ.Keep(this, OverTaskbar);
        Microsoft.Win32.SystemEvents.DisplaySettingsChanged += (_, _) =>
            Dispatcher.BeginInvoke(DispatcherPriority.Background, () => KeepOnScreen());

        toastTimer.Tick += (_, _) => { toastTimer.Stop(); Toast.IsOpen = false; };
        panel.BusyChanged += SetBusy;
        panel.Notify += ShowToast;
        panel.ZenReadyChanged += ready => ZenDot.Visibility = ready ? Visibility.Visible : Visibility.Collapsed;
    }

    // Top of the main screen, left of centre so it does not sit on Kit Helper's K or Quick Launcher.
    void MoveToDefault()
    {
        var wa = SystemParameters.WorkArea;
        Left = wa.Left + (wa.Width - Width) / 2 - 70;
        Top = wa.Top + 4;
    }

    void DefaultPosition_Click(object sender, RoutedEventArgs e) => MoveToMainScreen();

    public void MoveToMainScreen()
    {
        MoveToDefault();
        Settings.Current.Remove("IconLeft");
        Settings.Current.Remove("IconTop");
        Settings.Current.Save();
        Activate();
        ShowToast("Here I am. Drag me wherever you like.");
        if (panel.IsVisible) panel.ShowNear(this);
    }

    protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
    {
        base.OnMouseLeftButtonDown(e);
        if (e.ClickCount >= 2) return;

        double startLeft = Left, startTop = Top;
        DragMove(); // returns on mouse up

        if (Math.Abs(Left - startLeft) < 3 && Math.Abs(Top - startTop) < 3)
            panel.Toggle();
        else
        {
            KeepOnScreen();
            Settings.Current.SetDouble("IconLeft", Left);
            Settings.Current.SetDouble("IconTop", Top);
            Settings.Current.Save();
            if (panel.IsVisible) panel.ShowNear(this);
        }
    }

    public void ShowToast(string text)
    {
        ToastText.Text = text;
        Toast.IsOpen = false;   // re-open so the popup re-measures for the new text
        Toast.IsOpen = true;
        toastTimer.Stop();
        toastTimer.Start();
    }

    void SetBusy(bool busy)
    {
        BusyRing.Visibility = busy ? Visibility.Visible : Visibility.Collapsed;
        BusyRotation.BeginAnimation(RotateTransform.AngleProperty, busy
            ? new DoubleAnimation(0, 360, TimeSpan.FromSeconds(2)) { RepeatBehavior = RepeatBehavior.Forever }
            : null);
    }

    /// <summary>Moves the icon fully onto the monitor it is on (taskbar included). True if it moved.</summary>
    public bool KeepOnScreen()
    {
        var h = new System.Windows.Interop.WindowInteropHelper(this).Handle;
        var src = PresentationSource.FromVisual(this);
        if (h == IntPtr.Zero || src?.CompositionTarget == null) return false;
        var px = System.Windows.Forms.Screen.FromHandle(h).Bounds;
        var toDip = src.CompositionTarget.TransformFromDevice;
        var tl = toDip.Transform(new Point(px.Left, px.Top));
        var br = toDip.Transform(new Point(px.Right, px.Bottom));
        double l = Math.Max(tl.X, Math.Min(Left, br.X - Width));
        double t = Math.Max(tl.Y, Math.Min(Top, br.Y - Height));
        if (Math.Abs(l - Left) < 0.5 && Math.Abs(t - Top) < 0.5) return false;
        Left = l;
        Top = t;
        return true;
    }

    bool OverTaskbar()
    {
        var h = new System.Windows.Interop.WindowInteropHelper(this).Handle;
        if (h == IntPtr.Zero || !IsVisible) return false;
        var wa = System.Windows.Forms.Screen.FromHandle(h).WorkingArea;
        return TaskbarZ.GetWindowRect(h, out var r) && (r.L < wa.Left || r.T < wa.Top || r.R > wa.Right || r.B > wa.Bottom);
    }

    static bool IsOnScreen(double left, double top) =>
        left >= SystemParameters.VirtualScreenLeft - 10 &&
        top >= SystemParameters.VirtualScreenTop - 10 &&
        left <= SystemParameters.VirtualScreenLeft + SystemParameters.VirtualScreenWidth - 30 &&
        top <= SystemParameters.VirtualScreenTop + SystemParameters.VirtualScreenHeight - 30;

    // Right-click → Switch to space: every account, the active one ticked.
    void Menu_Opened(object sender, RoutedEventArgs e)
    {
        MenuToggle.Header = panel.IsVisible ? "Hide panel" : "Show panel";
        MenuSwitch.Items.Clear();
        foreach (var a in panel.Accounts)
        {
            var acc = a;
            var mi = new MenuItem
            {
                Header = $"{a.Acc}   {a.Name}".Replace("_", "__"),
                IsChecked = panel.IsActiveAccount(a),
                ToolTip = string.Join("  ·  ", a.Topics),
            };
            mi.Click += async (_, _) => await panel.SwitchToAccount(acc);
            MenuSwitch.Items.Add(mi);
        }
        MenuSwitch.IsEnabled = MenuSwitch.Items.Count > 0;
        MenuPush.IsEnabled = !panel.Pushing;
    }

    void Toggle_Click(object sender, RoutedEventArgs e) => panel.Toggle();
    async void Push_Click(object sender, RoutedEventArgs e) => await panel.PushTicked();
    async void CloseTabs_Click(object sender, RoutedEventArgs e) => await panel.CloseTabs(null);
    void StartZen_Click(object sender, RoutedEventArgs e) => panel.StartZen();
    void Sync_Click(object sender, RoutedEventArgs e) { panel.ShowNear(this); panel.SyncSpaces(); }
    void Exit_Click(object sender, RoutedEventArgs e) => Program.Exit();
}
