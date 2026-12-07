using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Threading;

namespace YtFeedTool;

/// <summary>The panel: accounts on the left (click = switch Zen space), Keywords / Account topics /
/// Push searches on the right. Opened from the floating icon and hidden again as soon as focus goes
/// elsewhere, like Kit Helper's - unless pinned.</summary>
public partial class MainWindow : Window
{
    public Window? Anchor;
    public event Action<bool>? BusyChanged;
    public event Action<string>? Notify;
    public event Action<bool>? ZenReadyChanged;

    readonly AppConfig cfg;
    List<ZenSpace> spaces = new();
    bool closing;
    string? activeSpace;
    readonly Dictionary<int, Button> accButtons = new();
    readonly Dictionary<string, List<string>> suggestions = new(StringComparer.OrdinalIgnoreCase);
    readonly HashSet<int> pushOff = new();
    readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromSeconds(2) };
    CancellationTokenSource? pushCts;
    bool switching, statusBusy, loading, menuOpen;
    int modalDepth, busyCount;
    ZenState lastState = (ZenState)(-1);

    public IReadOnlyList<Account> Accounts => cfg.Accounts;
    public bool Pushing => pushCts != null;

    public MainWindow(string configPath)
    {
        InitializeComponent();
        TxtVersion.Text = BuildInfo.Text;
        cfg = new AppConfig(configPath);

        var s = Settings.Current;
        loading = true;
        (s.Get("Mode") == "all" ? RbAll : RbRandom).IsChecked = true;
        NumPerTopic.Text = s.GetInt("PerTopic", 1).ToString();
        NumMax.Text = s.GetInt("Max", 6).ToString();
        NumGroup.Text = s.GetInt("Group", 7).ToString();
        NumDelay.Text = s.GetInt("Delay", 3).ToString();
        NumWait.Text = s.GetInt("Wait", 45).ToString();
        foreach (var x in s.Get("PushOff").Split(',', StringSplitOptions.RemoveEmptyEntries))
            if (int.TryParse(x, out int n)) pushOff.Add(n);
        BtnPin.IsChecked = s.Get("Pinned") == "1";
        ChkCloseFirst.IsChecked = s.Get("CloseFirst") == "1";
        Topmost = BtnPin.IsChecked == true;
        loading = false;

        LoadSpaces();
        RebuildAccountButtons();
        RefreshAll();
        (s.Get("Tab") switch { "topics" => TabTopics, "push" => TabPush, _ => TabKeywords }).IsChecked = true;

        KeyDown += (_, e) => { if (e.Key == Key.Escape) HidePanel(); };
        Closing += (_, e) => { if (!Program.Exiting) { e.Cancel = true; HidePanel(); } };
        Deactivated += (_, _) => AutoHide();

        // Runs while hidden too: keeps the orb's "Zen ready" dot and the active account current.
        timer.Tick += async (_, _) => await UpdateStatusAsync();
        timer.Start();
        Dispatcher.BeginInvoke(async () => await UpdateStatusAsync());
    }

    // ================================================================ tabs

    void Tab_Checked(object sender, RoutedEventArgs e)
    {
        if (PageKeywords == null) return;
        PageKeywords.Visibility = sender == TabKeywords ? Visibility.Visible : Visibility.Collapsed;
        PageTopics.Visibility = sender == TabTopics ? Visibility.Visible : Visibility.Collapsed;
        PagePush.Visibility = sender == TabPush ? Visibility.Visible : Visibility.Collapsed;
    }

    void ShowTab(RadioButton tab) => tab.IsChecked = true;

    // ================================================================ accounts column

    void RebuildAccountButtons()
    {
        AccPanel.Children.Clear();
        accButtons.Clear();
        foreach (var a in cfg.Accounts)
        {
            var acc = a;
            var badge = new Border
            {
                Width = 24, Height = 24, CornerRadius = new CornerRadius(12), Margin = new Thickness(0, 0, 8, 0),
                Background = (Brush)FindResource("SurfaceHi"),
                Child = new TextBlock
                {
                    Text = a.Acc.ToString(), FontSize = 11, FontWeight = FontWeights.SemiBold,
                    HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center,
                },
            };
            var content = new DockPanel();
            content.Children.Add(badge);
            content.Children.Add(new TextBlock { Text = a.Name, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis });

            var b = new Button { Style = (Style)FindResource("AccountButton"), Width = 163, Content = content };
            System.Windows.Automation.AutomationProperties.SetName(b, $"Account {a.Acc} {a.Name}");
            b.Click += async (_, _) => await SwitchToAccount(acc);

            var menu = new ContextMenu();
            menu.Items.Add(Item("Switch to this space", async () => await SwitchToAccount(acc), bold: true));
            menu.Items.Add(Item("Open YouTube home in this space", async () => await OpenHome(acc)));
            menu.Items.Add(Item("Push searches to this account only", async () => await PushAccounts(new[] { acc })));
            menu.Items.Add(Item("Close tabs in this space", async () => await CloseTabs(new[] { acc })));
            menu.Items.Add(new Separator());
            menu.Items.Add(Item("Edit this account's topics", () => { ShowTab(TabTopics); LstAcc.SelectedIndex = cfg.Accounts.IndexOf(acc); }));
            menu.Opened += (_, _) => menuOpen = true;
            menu.Closed += (_, _) => menuOpen = false;
            b.ContextMenu = menu;

            accButtons[a.Acc] = b;
            AccPanel.Children.Add(b);
        }
        TxtAccounts.Text = $"ACCOUNTS  ·  {cfg.Accounts.Count}";
        HighlightActive();
    }

    static MenuItem Item(string header, Action click, bool bold = false)
    {
        var mi = new MenuItem { Header = header };
        if (bold) mi.FontWeight = FontWeights.SemiBold;
        mi.Click += (_, _) => click();
        return mi;
    }

    public bool IsActiveAccount(Account a)
    {
        if (activeSpace == null) return false;
        if (a.Space.Length > 0) return a.Space == activeSpace;
        return spaces.FirstOrDefault(s => s.Uuid == activeSpace)?.Name.Equals(a.Name, StringComparison.OrdinalIgnoreCase) == true;
    }

    void HighlightActive()
    {
        foreach (var a in cfg.Accounts)
            if (accButtons.TryGetValue(a.Acc, out var b) && (string?)b.Tag != "busy")
                b.Tag = IsActiveAccount(a) ? "active" : null;
        var cur = cfg.Accounts.FirstOrDefault(IsActiveAccount);
        TxtActive.Text = cur == null ? "" : $"Active space:  {cur.Acc}. {cur.Name}   ·   {string.Join(" · ", cur.Topics)}";
    }

    void RefreshAccountTooltips()
    {
        foreach (var a in cfg.Accounts)
            if (accButtons.TryGetValue(a.Acc, out var b))
                b.ToolTip = a.Topics.Count == 0 ? "No topics yet" : string.Join("  ·  ", a.Topics);
    }

    // ================================================================ refresh

    void RefreshAll()
    {
        RefreshTopicsList();
        int accSel = LstAcc.SelectedIndex;
        LstAcc.Items.Clear();
        foreach (var a in cfg.Accounts) LstAcc.Items.Add(new ListBoxItem { Content = AccRow(a), Tag = a });
        LstAcc.SelectedIndex = accSel >= 0 && accSel < LstAcc.Items.Count ? accSel : (LstAcc.Items.Count > 0 ? 0 : -1);
        RebuildPushToggles();
        RefreshAccountTooltips();
    }

    static DockPanel ListRow(string name, string count)
    {
        var d = new DockPanel();
        var c = new TextBlock { Text = count, Foreground = new SolidColorBrush(Color.FromRgb(0x9A, 0xA0, 0xAA)), Margin = new Thickness(8, 0, 0, 0) };
        DockPanel.SetDock(c, Dock.Right);
        d.Children.Add(c);
        d.Children.Add(new TextBlock { Text = name, TextTrimming = TextTrimming.CharacterEllipsis });
        return d;
    }

    static DockPanel AccRow(Account a) => ListRow($"{a.Acc}.  {a.Name}", a.Topics.Count.ToString());

    void RefreshTopicsList(string? select = null)
    {
        var current = select ?? SelectedTopic()?.Name;
        loading = true;
        LstTopics.Items.Clear();
        foreach (var t in cfg.Topics) LstTopics.Items.Add(new ListBoxItem { Content = ListRow(t.Name, t.Keywords.Count.ToString()), Tag = t });
        int idx = current == null ? 0 : cfg.Topics.FindIndex(t => t.Name == current);
        LstTopics.SelectedIndex = cfg.Topics.Count == 0 ? -1 : Math.Max(0, idx);
        loading = false;
        RefreshChips();
    }

    Topic? SelectedTopic() => (LstTopics.SelectedItem as ListBoxItem)?.Tag as Topic;
    Account? SelectedAccount() => (LstAcc.SelectedItem as ListBoxItem)?.Tag as Account;

    void Topics_SelectionChanged(object sender, SelectionChangedEventArgs e) { if (!loading) RefreshChips(); }

    // ================================================================ keywords page

    void RefreshChips()
    {
        KwChips.Children.Clear();
        SuggestChips.Children.Clear();
        SuggestHead.Visibility = Visibility.Collapsed;
        var t = SelectedTopic();
        if (t == null) { TxtTopicTitle.Text = "No topics"; TxtTopicUsers.Text = "Add a topic on the left."; return; }

        var users = cfg.AccountsUsing(t.Name).Select(a => a.Acc.ToString()).ToList();
        TxtTopicTitle.Text = $"{t.Name}  ·  {t.Keywords.Count} keywords";
        TxtTopicUsers.Text = users.Count == 0 ? "Not used by any account yet (tick it in Account topics)" : "Used by accounts " + string.Join(", ", users);
        foreach (var kw in t.Keywords) KwChips.Children.Add(MakeChip(t, kw));

        if (suggestions.TryGetValue(t.Name, out var sugg))
        {
            sugg.RemoveAll(s => t.Keywords.Contains(s, StringComparer.OrdinalIgnoreCase));
            SuggestHead.Visibility = Visibility.Visible;
            TxtSuggestHead.Text = sugg.Count == 0 ? "TRENDING  ·  no new suggestions" : $"TRENDING ON YOUTUBE  ·  {sugg.Count} ideas, click to add";
            BtnAddAll.Visibility = sugg.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
            foreach (var s in sugg)
            {
                var kw = s;
                var b = new Button { Style = (Style)FindResource("SuggestChip"), Content = "+  " + s, ToolTip = "Add to " + t.Name };
                b.Click += (_, _) => AddSuggestions(t, new List<string> { kw });
                SuggestChips.Children.Add(b);
            }
        }
    }

    FrameworkElement MakeChip(Topic t, string kw)
    {
        var x = new Button
        {
            Content = "✕", Style = (Style)FindResource("ChromeButton"), FontSize = 10, MinHeight = 22,
            Padding = new Thickness(7, 0, 7, 0), Margin = new Thickness(4, 0, 0, 0), ToolTip = "Remove",
        };
        x.Click += (_, _) =>
        {
            t.Keywords.Remove(kw);
            Save();
            RefreshTopicsList(t.Name);
            Log($"Removed \"{kw}\" from {t.Name}");
        };
        var row = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
        row.Children.Add(new TextBlock { Text = kw, VerticalAlignment = VerticalAlignment.Center });
        row.Children.Add(x);
        return new Border { Style = (Style)FindResource("KeywordChip"), Child = row };
    }

    void AddSuggestions(Topic t, List<string> kws)
    {
        int added = 0;
        foreach (var k in kws)
            if (!t.Keywords.Contains(k, StringComparer.OrdinalIgnoreCase)) { t.Keywords.Add(k); added++; }
        if (suggestions.TryGetValue(t.Name, out var sugg)) sugg.RemoveAll(s => kws.Contains(s, StringComparer.OrdinalIgnoreCase));
        if (added == 0) return;
        Save();
        RefreshTopicsList(t.Name);
        Log($"Added {added} trending keyword(s) to {t.Name}");
    }

    void AddAllSuggest_Click(object sender, RoutedEventArgs e)
    {
        var t = SelectedTopic();
        if (t != null && suggestions.TryGetValue(t.Name, out var s)) AddSuggestions(t, s.ToList());
    }

    void ClearSuggest_Click(object sender, RoutedEventArgs e)
    {
        var t = SelectedTopic();
        if (t == null) return;
        suggestions.Remove(t.Name);
        RefreshChips();
    }

    async void Suggest_Click(object sender, RoutedEventArgs e)
    {
        var t = SelectedTopic();
        if (t == null || !BtnSuggest.IsEnabled) return;
        BtnSuggest.IsEnabled = false;
        BtnSuggest.Content = "Searching…";
        SetBusy(true);
        try
        {
            var list = await Suggest.ForTopic(t);
            suggestions[t.Name] = list;
            if (SelectedTopic() == t) RefreshChips();
            Log(list.Count == 0 ? $"No new suggestions for {t.Name} (check the internet connection)." : $"{list.Count} trending ideas for {t.Name}");
        }
        catch (Exception ex) { Log("Suggest failed: " + ex.Message); }
        finally
        {
            BtnSuggest.IsEnabled = true;
            BtnSuggest.Content = "✨  Suggest trending";
            SetBusy(false);
        }
    }

    void Kw_KeyDown(object sender, KeyEventArgs e) { if (e.Key == Key.Enter) { e.Handled = true; AddKeywords(); } }
    void AddKw_Click(object sender, RoutedEventArgs e) => AddKeywords();

    void AddKeywords()
    {
        var t = SelectedTopic();
        if (t == null) return;
        var parts = TxtKw.Text.Split(new[] { ',', ';', '\n', '\r' }, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        int added = 0;
        foreach (var p in parts)
            if (!t.Keywords.Contains(p, StringComparer.OrdinalIgnoreCase)) { t.Keywords.Add(p); added++; }
        TxtKw.Clear();
        if (added == 0) return;
        Save();
        RefreshTopicsList(t.Name);
        TxtKw.Focus();
        Log($"Added {added} keyword(s) to {t.Name}");
    }

    void NewTopic_KeyDown(object sender, KeyEventArgs e) { if (e.Key == Key.Enter) { e.Handled = true; AddTopic(); } }
    void AddTopic_Click(object sender, RoutedEventArgs e) => AddTopic();

    void AddTopic()
    {
        var name = TxtNewTopic.Text.Trim();
        if (name.Length == 0) return;
        if (cfg.GetTopic(name) != null) { Info($"Topic \"{name}\" already exists."); return; }
        cfg.Topics.Add(new Topic { Name = name });
        TxtNewTopic.Clear();
        Save();
        RefreshTopicsList(name);
        RefreshAccTopics();
        TxtKw.Focus();
        Log($"Added topic {name}");
    }

    void DeleteTopic_Click(object sender, RoutedEventArgs e)
    {
        var t = SelectedTopic();
        if (t == null) return;
        var users = cfg.AccountsUsing(t.Name).ToList();
        var msg = $"Delete topic \"{t.Name}\" and its {t.Keywords.Count} keywords?" +
                  (users.Count > 0 ? $"\n\nIt will also be removed from accounts: {string.Join(", ", users.Select(u => u.Acc))}" : "");
        if (!Ask(msg, MessageBoxImage.Warning)) return;
        cfg.Topics.Remove(t);
        foreach (var a in users) a.Topics.RemoveAll(x => x.Equals(t.Name, StringComparison.OrdinalIgnoreCase));
        Save();
        RefreshAll();
        Log($"Deleted topic {t.Name}");
    }

    // A grey hint sits on top of an empty field (the TextBlock next to it in the same Grid).
    void Hinted_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (sender is TextBox tb && tb.Parent is Grid g)
            foreach (var hint in g.Children.OfType<TextBlock>())
                hint.Visibility = tb.Text.Length == 0 ? Visibility.Visible : Visibility.Collapsed;
    }

    // ================================================================ account topics page

    void Acc_SelectionChanged(object sender, SelectionChangedEventArgs e) => RefreshAccTopics();

    void RefreshAccTopics()
    {
        TopicToggles.Children.Clear();
        var a = SelectedAccount();
        if (a == null) { TxtAccTitle.Text = ""; return; }
        TxtAccTitle.Text = $"{a.Acc}.  {a.Name}  ·  {a.Topics.Count} topics";
        foreach (var t in cfg.Topics)
        {
            var tb = new ToggleButton
            {
                Style = (Style)FindResource("Chip"),
                Content = $"{t.Name}  ({t.Keywords.Count})",
                IsChecked = a.Topics.Contains(t.Name, StringComparer.OrdinalIgnoreCase),
                Tag = t.Name,
            };
            tb.Click += (_, _) => SaveAccTopics(a);
            TopicToggles.Children.Add(tb);
        }
    }

    void SaveAccTopics(Account a)
    {
        a.Topics = TopicToggles.Children.OfType<ToggleButton>().Where(t => t.IsChecked == true).Select(t => (string)t.Tag).ToList();
        Save();
        TxtAccTitle.Text = $"{a.Acc}.  {a.Name}  ·  {a.Topics.Count} topics";
        if (LstAcc.SelectedItem is ListBoxItem li) li.Content = AccRow(a);
        RefreshAccountTooltips();
        HighlightActive();
        RefreshChips();
    }

    // ================================================================ Zen

    void LoadSpaces()
    {
        try { spaces = Zen.ReadSpaces(cfg.ZenProfile); }
        catch (Exception ex) { spaces = new(); Log("Could not read Zen spaces: " + ex.Message); }
    }

    ZenSpace? FindSpace(Account a) =>
        spaces.FirstOrDefault(x => a.Space.Length > 0 && x.Uuid == a.Space)
        ?? spaces.FirstOrDefault(x => x.Name.Equals(a.Name, StringComparison.OrdinalIgnoreCase));

    ZenSpace? SpaceFor(Account a)
    {
        var s = FindSpace(a);
        if (s == null) { LoadSpaces(); s = FindSpace(a); }
        return s;
    }

    void Sync_Click(object sender, RoutedEventArgs e) => SyncSpaces();

    /// <summary>Makes the account list match Zen's spaces: picks up added, deleted and renamed
    /// spaces, then updates the routing rules (Zen must be closed for that part).</summary>
    public void SyncSpaces()
    {
        LoadSpaces();
        if (spaces.Count == 0)
        {
            Info("Could not read any Zen spaces. If you just created one, wait ~15 seconds (Zen saves its spaces periodically) and try again.");
            return;
        }
        var report = new List<string>();
        bool changed = false;
        var matched = new HashSet<string>();

        // existing accounts: link to space id, follow renames
        foreach (var a in cfg.Accounts)
        {
            var sp = FindSpace(a);
            if (sp == null || matched.Contains(sp.Uuid)) continue;
            matched.Add(sp.Uuid);
            if (a.Space != sp.Uuid) { a.Space = sp.Uuid; changed = true; }
            if (!a.Name.Equals(sp.Name, StringComparison.Ordinal))
            {
                report.Add($"Renamed: {a.Name} → {sp.Name}");
                a.Name = sp.Name;
                changed = true;
            }
        }

        // accounts whose space is gone
        var gone = cfg.Accounts.Where(a => a.Space.Length == 0 || !matched.Contains(a.Space)).ToList();
        if (gone.Count > 0)
        {
            var names = string.Join("\n", gone.Select(g => $"  {g.Acc}. {g.Name}"));
            if (Ask($"These accounts have no Zen space any more:\n\n{names}\n\nRemove them from the tool? (Only the account and its topic ticks are removed - keywords stay.)"))
            {
                foreach (var g in gone) cfg.Accounts.Remove(g);
                report.Add("Removed: " + string.Join(", ", gone.Select(g => g.Name)));
                changed = true;
            }
        }

        // new spaces -> new accounts
        var added = new List<Account>();
        foreach (var sp in spaces.Where(s => !matched.Contains(s.Uuid)))
        {
            var a = new Account
            {
                Acc = cfg.Accounts.Count == 0 ? 1 : cfg.Accounts.Max(x => x.Acc) + 1,
                Name = sp.Name,
                Space = sp.Uuid,
            };
            cfg.Accounts.Add(a);
            added.Add(a);
        }
        if (added.Count > 0) { report.Add("Added: " + string.Join(", ", added.Select(a => $"{a.Acc}. {a.Name}"))); changed = true; }

        if (changed)
        {
            Save();
            RebuildAccountButtons();
            RefreshAll();
        }

        // routing rules
        if (Zen.RoutingUpToDate(cfg.ZenProfile, cfg.Accounts))
            report.Add($"Routing rules: up to date ({cfg.Accounts.Count}).");
        else if (Zen.GetState() == ZenState.NotRunning)
        {
            try
            {
                var (n, missing) = Zen.WriteRouting(cfg.ZenProfile, cfg.Accounts);
                report.Add($"Routing rules: updated ({n})." + (missing.Count > 0 ? " No space for: " + string.Join(", ", missing) : ""));
            }
            catch (Exception ex) { report.Add("Routing rules: update failed - " + ex.Message); }
        }
        else
            report.Add("Routing rules need updating: close Zen completely, then press Sync spaces again.");

        if (!changed) report.Insert(0, $"No space changes ({spaces.Count} spaces).");
        foreach (var r in report) Log(r);
        Info(string.Join("\n", report) +
             (added.Count > 0 ? "\n\nNew accounts have no topics yet - tick them in the Account topics tab." : ""));

        if (added.Count > 0)
        {
            ShowTab(TabTopics);
            LstAcc.SelectedIndex = cfg.Accounts.IndexOf(added[0]);
        }
    }

    void Reload_Click(object sender, RoutedEventArgs e)
    {
        cfg.Load();
        LoadSpaces();
        RebuildAccountButtons();
        RefreshAll();
        Log("Reloaded topics.json and Zen spaces.");
    }

    async Task UpdateStatusAsync()
    {
        if (statusBusy) return;
        statusBusy = true;
        try
        {
            var state = await Task.Run(Zen.GetState);
            activeSpace = state == ZenState.NotRunning ? null : Zen.GetActiveSpace(cfg.ZenProfile);
            if (state != lastState)
            {
                lastState = state;
                (TxtZen.Text, ZenDot.Fill) = state switch
                {
                    ZenState.RunningOk => ("Zen ready", (Brush)FindResource("Ok")),
                    ZenState.RunningNoRemote => ("Zen was opened by the portable launcher: close it, then Start Zen here", (Brush)FindResource("Warn")),
                    _ => ("Zen not running", (Brush)FindResource("Dim")),
                };
                BtnStartZen.Visibility = state == ZenState.RunningOk ? Visibility.Collapsed : Visibility.Visible;
                ZenReadyChanged?.Invoke(state == ZenState.RunningOk);
            }
            if (spaces.Count == 0) LoadSpaces();
            HighlightActive();
        }
        catch { }
        finally { statusBusy = false; }
    }

    void StartZen_Click(object sender, RoutedEventArgs e) => StartZen();

    public void StartZen()
    {
        switch (Zen.GetState())
        {
            case ZenState.RunningOk: Say("Zen is already running."); return;
            case ZenState.RunningNoRemote:
                Info("Zen was opened with the portable launcher, which ignores tabs sent from this tool.\n\nClose Zen completely, then press Start Zen here.");
                return;
        }
        Zen.Start(cfg.ZenExe, cfg.ZenProfile);
        Say("Starting Zen…");
    }

    /// <summary>Makes sure Zen accepts tabs from us; starts it if closed.</summary>
    async Task<bool> EnsureZenReady(CancellationToken ct = default)
    {
        if (Zen.RoutingRuleCount(cfg.ZenProfile) == 0)
        {
            Info("No routing rules yet. Close Zen and press \"Sync spaces\" first.");
            return false;
        }
        switch (Zen.GetState())
        {
            case ZenState.RunningOk: return true;
            case ZenState.RunningNoRemote:
                Info("Zen was opened with the portable launcher, which ignores tabs sent from this tool.\n\nClose Zen completely and try again: the tool will start Zen itself.");
                return false;
            default:
                Say("Zen is not running: starting it (20 s)…");
                Zen.Start(cfg.ZenExe, cfg.ZenProfile);
                await Task.Delay(20000, ct);
                return true;
        }
    }

    public async Task SwitchToAccount(Account a)
    {
        if (switching) return;
        if (Zen.GetState() == ZenState.NotRunning) { Say("Zen is not running."); return; }
        var sp = SpaceFor(a);
        if (sp == null) { Info($"No Zen space named \"{a.Name}\". Press Sync spaces."); return; }
        switching = true;
        accButtons.TryGetValue(a.Acc, out var b);
        if (b != null) b.Tag = "busy";
        SetBusy(true);
        try
        {
            var ok = await Zen.SwitchTo(cfg.ZenProfile, spaces, sp.Uuid);
            if (!ok) Say($"Could not confirm the switch to {a.Name}. Try again, or open the space from Zen.");
        }
        finally
        {
            if (b != null) b.Tag = null;
            switching = false;
            SetBusy(false);
            await UpdateStatusAsync();
        }
    }

    async Task OpenHome(Account a)
    {
        if (!await EnsureZenReady()) return;
        Zen.OpenTabs(cfg.ZenExe, cfg.ZenProfile, new[] { Zen.HomeUrl(a.Acc) });
        Log($"Opened YouTube home in {a.Name}'s space");
    }

    // ================================================================ push page

    void RebuildPushToggles()
    {
        PushToggles.Children.Clear();
        foreach (var a in cfg.Accounts)
        {
            var acc = a;
            var tb = new ToggleButton
            {
                Style = (Style)FindResource("Chip"), Content = $"{a.Acc}  {a.Name}", Tag = a,
                IsChecked = !pushOff.Contains(a.Acc), MinHeight = 26,
            };
            tb.Click += (_, _) =>
            {
                if (tb.IsChecked == true) pushOff.Remove(acc.Acc); else pushOff.Add(acc.Acc);
                UpdatePushCount();
            };
            PushToggles.Children.Add(tb);
        }
        UpdatePushCount();
    }

    void UpdatePushCount() => TxtPushTo.Text = $"Push to  ·  {TickedAccounts().Count} of {cfg.Accounts.Count} accounts";

    List<Account> TickedAccounts() => cfg.Accounts.Where(a => !pushOff.Contains(a.Acc)).ToList();

    void SetAllPush(bool on)
    {
        pushOff.Clear();
        if (!on) foreach (var a in cfg.Accounts) pushOff.Add(a.Acc);
        foreach (var tb in PushToggles.Children.OfType<ToggleButton>()) tb.IsChecked = on;
        UpdatePushCount();
    }

    void PushAll_Click(object sender, RoutedEventArgs e) => SetAllPush(true);
    void PushNone_Click(object sender, RoutedEventArgs e) => SetAllPush(false);

    void Mode_Changed(object sender, RoutedEventArgs e) { }
    void NumPerTopic_Focus(object sender, KeyboardFocusChangedEventArgs e) => RbRandom.IsChecked = true;
    void NumMax_Focus(object sender, KeyboardFocusChangedEventArgs e) => RbAll.IsChecked = true;

    static int Num(TextBox t, int min, int max, int fallback)
    {
        int v = int.TryParse(t.Text.Trim(), out int n) ? Math.Clamp(n, min, max) : fallback;
        t.Text = v.ToString();
        return v;
    }

    List<PlannedAccount> BuildPlan(IEnumerable<Account> accounts) =>
        RbAll.IsChecked == true ? Planner.SpreadAll(cfg, accounts, Num(NumMax, 1, 20, 6))
                                : Planner.RandomPerTopic(cfg, accounts, Num(NumPerTopic, 1, 5, 1));

    PreviewWindow? preview;

    /// <summary>Opens (or refreshes) the preview window: it does not block the panel.</summary>
    void Preview_Click(object sender, RoutedEventArgs e)
    {
        if (preview == null)
        {
            preview = new PreviewWindow(() => BuildPlan(TickedAccounts()), PushPlan);
            preview.Owner = this;   // always above the panel; stays open when the panel hides
            preview.Closed += (_, _) => preview = null;
        }
        preview.Show(BuildPlan(TickedAccounts()));
    }

    // ================================================================ close tabs

    async void CloseTabs_Click(object sender, RoutedEventArgs e) => await CloseTabs(null);

    /// <summary>Closes the normal tabs of these accounts' spaces (null = every space). Pinned tabs and
    /// Essentials stay. Zen is closed for this (it rewrites its tab list on exit) and started again.</summary>
    public async Task<bool> CloseTabs(IReadOnlyCollection<Account>? accounts, bool confirm = true)
    {
        if (closing) return false;
        HashSet<string>? uuids = null;
        string what = "every space";
        if (accounts != null)
        {
            uuids = accounts.Select(SpaceFor).Where(s => s != null).Select(s => s!.Uuid).ToHashSet();
            if (uuids.Count == 0) { Say("None of these accounts has a Zen space: press Sync spaces."); return false; }
            what = accounts.Count == 1 ? $"space \"{accounts.First().Name}\"" : $"{uuids.Count} spaces";
        }
        var state = Zen.GetState();
        if (confirm && !Ask($"Close all tabs in {what}?\n\nPinned tabs and Essentials stay." +
                            (state != ZenState.NotRunning ? "\nZen will close and start again (about 20 s)." : ""),
                            MessageBoxImage.Warning))
            return false;

        closing = true;
        SetBusy(true);
        try
        {
            if (state != ZenState.NotRunning)
            {
                Say("Closing Zen…");
                if (!await Task.Run(() => Zen.Quit(45000)))
                {
                    Info("Zen did not close. If it is asking you to confirm closing the tabs, confirm it and try again; otherwise close Zen yourself and try again.");
                    return false;
                }
                await Task.Delay(1500);   // let the last session write settle
            }
            int n = await Task.Run(() => Zen.CloseTabs(cfg.ZenProfile, ws => uuids == null || (ws != null && uuids.Contains(ws))));
            Say($"Closed {n} tab{(n == 1 ? "" : "s")} in {what}.");
            if (state != ZenState.NotRunning)
            {
                Zen.Start(cfg.ZenExe, cfg.ZenProfile);
                Say("Starting Zen again…");
                await Task.Delay(20000);
                await UpdateStatusAsync();
            }
            return true;
        }
        catch (Exception ex)
        {
            Info("Could not close the tabs:\n" + ex.Message);
            return false;
        }
        finally
        {
            closing = false;
            SetBusy(false);
        }
    }

    void CloseFirst_Click(object sender, RoutedEventArgs e) => SaveState();

    async void Push_Click(object sender, RoutedEventArgs e) => await PushTicked();
    void Stop_Click(object sender, RoutedEventArgs e) => pushCts?.Cancel();
    void ClearLog_Click(object sender, RoutedEventArgs e) => LogBox.Clear();

    public Task PushTicked() => PushAccounts(TickedAccounts());

    Task PushAccounts(IEnumerable<Account> accounts) => PushPlan(BuildPlan(accounts));

    /// <summary>Pushes a plan as given (the preview's "Push this pick" passes the pick it shows).</summary>
    async Task PushPlan(List<PlannedAccount> fullPlan)
    {
        var plan = fullPlan.Where(p => p.Searches.Count > 0).ToList();
        if (plan.Count == 0) { Say("Nothing to push: no accounts ticked, or their topics have no keywords."); return; }
        if (pushCts != null) { Say("A push is already running."); return; }

        ShowTab(TabPush);
        pushCts = new CancellationTokenSource();
        var ct = pushCts.Token;
        BtnPush.IsEnabled = false;
        BtnStop.IsEnabled = true;
        SetBusy(true);
        int group = Num(NumGroup, 1, 50, 7), delay = Num(NumDelay, 1, 30, 3) * 1000, wait = Num(NumWait, 0, 300, 45) * 1000;
        try
        {
            if (ChkCloseFirst.IsChecked == true)
            {
                Log("Closing the old tabs in these spaces first…");
                if (!await CloseTabs(plan.Select(p => p.Account).ToList(), confirm: false)) return;
            }
            if (!await EnsureZenReady(ct)) return;
            Log($"Pushing {plan.Sum(p => p.Searches.Count)} tabs to {plan.Count} accounts…");
            for (int i = 0; i < plan.Count; i++)
            {
                ct.ThrowIfCancellationRequested();
                if (i > 0 && i % group == 0 && wait > 0)
                {
                    Log($"Waiting {wait / 1000} s for this group to load…");
                    await Task.Delay(wait, ct);
                }
                var p = plan[i];
                Zen.OpenTabs(cfg.ZenExe, cfg.ZenProfile, p.Searches.Select(s => Zen.SearchUrl(s.Keyword, p.Account.Acc)));
                Log($"{p.Account.Acc,2} {p.Account.Name}: " + string.Join(" | ", p.Searches.Select(s => s.Keyword)));
                if (i < plan.Count - 1) await Task.Delay(delay, ct);
            }
            Say($"Done: {plan.Sum(p => p.Searches.Count)} tabs, each account's in its own space.");
        }
        catch (OperationCanceledException) { Say("Push stopped."); }
        catch (Exception ex) { Say("Push error: " + ex.Message); }
        finally
        {
            pushCts.Dispose();
            pushCts = null;
            BtnPush.IsEnabled = true;
            BtnStop.IsEnabled = false;
            SetBusy(false);
        }
    }

    // ================================================================ log / messages

    void Log(string s)
    {
        LogBox.AppendText($"[{DateTime.Now:HH:mm:ss}] {s}{Environment.NewLine}");
        LogBox.ScrollToEnd();
        TxtStatus.Text = s.Split('\n')[0];
    }

    /// <summary>Log, and a toast at the orb when the panel is hidden.</summary>
    void Say(string s)
    {
        Log(s);
        if (!IsVisible) Notify?.Invoke(s);
    }

    void SetBusy(bool on)
    {
        busyCount = Math.Max(0, busyCount + (on ? 1 : -1));
        BusyChanged?.Invoke(busyCount > 0);
    }

    void Save()
    {
        try { cfg.Save(); }
        catch (Exception ex) { Info("Could not save topics.json:\n" + ex.Message); }
    }

    void Info(string msg) => Modal(() => IsVisible
        ? MessageBox.Show(this, msg, "YouTube Feed Tool")
        : MessageBox.Show(msg, "YouTube Feed Tool"));

    bool Ask(string msg, MessageBoxImage icon = MessageBoxImage.Question) => Modal(() => IsVisible
        ? MessageBox.Show(this, msg, "YouTube Feed Tool", MessageBoxButton.YesNo, icon)
        : MessageBox.Show(msg, "YouTube Feed Tool", MessageBoxButton.YesNo, icon)) == MessageBoxResult.Yes;

    T Modal<T>(Func<T> dialog)
    {
        modalDepth++;
        try { return dialog(); }
        finally { modalDepth--; if (IsVisible) Activate(); }
    }

    // ================================================================ show / hide

    public void ShowNear(Window? anchor)
    {
        anchor ??= Anchor;
        if (anchor == null) { Show(); Activate(); return; }
        // Next to the icon: below it when the icon is in the top half of the screen, above otherwise.
        var wa = WorkAreaOf(anchor);
        if (Height > wa.Height) Height = wa.Height;
        double iconCentre = anchor.Left + anchor.Width / 2;
        Left = Clamp(iconCentre - Width / 2, wa.Left, wa.Right - Width);
        double top = anchor.Top + anchor.Height / 2 < wa.Top + wa.Height / 2 ? anchor.Top + anchor.Height : anchor.Top - Height;
        Top = Clamp(top, wa.Top, wa.Bottom - Height);
        Show();
        Activate();
        _ = UpdateStatusAsync();
    }

    public void Toggle()
    {
        if (IsVisible) HidePanel();
        else ShowNear(Anchor);
    }

    void HidePanel()
    {
        SaveState();
        Hide();
    }

    public void SaveState()
    {
        var s = Settings.Current;
        s.Set("Mode", RbAll.IsChecked == true ? "all" : "random");
        s.Set("PerTopic", Num(NumPerTopic, 1, 5, 1).ToString());
        s.Set("Max", Num(NumMax, 1, 20, 6).ToString());
        s.Set("Group", Num(NumGroup, 1, 50, 7).ToString());
        s.Set("Delay", Num(NumDelay, 1, 30, 3).ToString());
        s.Set("Wait", Num(NumWait, 0, 300, 45).ToString());
        s.Set("PushOff", string.Join(",", pushOff));
        s.Set("Pinned", BtnPin.IsChecked == true ? "1" : "0");
        s.Set("CloseFirst", ChkCloseFirst.IsChecked == true ? "1" : "0");
        s.Set("Tab", TabTopics.IsChecked == true ? "topics" : TabPush.IsChecked == true ? "push" : "keywords");
        s.Save();
    }

    void Pin_Click(object sender, RoutedEventArgs e)
    {
        Topmost = BtnPin.IsChecked == true;
        SaveState();
    }

    void AutoHide()
    {
        if (!IsVisible || BtnPin.IsChecked == true || modalDepth > 0 || Program.Exiting || CursorOver(Anchor)) return;
        // A context menu took focus: not leaving the panel.
        Dispatcher.BeginInvoke(DispatcherPriority.Input, () =>
        {
            if (!IsActive && modalDepth == 0 && !menuOpen && Keyboard.FocusedElement is not MenuItem && preview?.IsActive != true) HidePanel();
        });
    }

    void Header_MouseLeftButtonDown(object sender, MouseButtonEventArgs e) => DragMove();
    void Hide_Click(object sender, RoutedEventArgs e) => HidePanel();

    static double Clamp(double v, double min, double max) => v < min ? min : v > max ? max : v;

    static Rect WorkAreaOf(Window w)
    {
        var h = new WindowInteropHelper(w).Handle;
        var source = PresentationSource.FromVisual(w);
        if (h == IntPtr.Zero || source?.CompositionTarget == null) return SystemParameters.WorkArea;
        var px = System.Windows.Forms.Screen.FromHandle(h).WorkingArea;
        var toDip = source.CompositionTarget.TransformFromDevice;
        return new Rect(toDip.Transform(new Point(px.Left, px.Top)), toDip.Transform(new Point(px.Right, px.Bottom)));
    }

    [System.Runtime.InteropServices.DllImport("user32.dll")]
    static extern bool GetCursorPos(out POINT p);
    struct POINT { public int X, Y; }

    static bool CursorOver(Window? w)
    {
        if (w == null || !w.IsVisible || !GetCursorPos(out POINT p)) return false;
        var local = w.PointFromScreen(new Point(p.X, p.Y));
        return local.X >= 0 && local.Y >= 0 && local.X <= w.ActualWidth && local.Y <= w.ActualHeight;
    }
}
