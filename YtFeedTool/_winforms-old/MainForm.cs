using System.Text;

namespace YtFeedTool;

public class MainForm : Form
{
    static readonly Color Bg = Color.FromArgb(28, 28, 32);
    static readonly Color PanelBg = Color.FromArgb(38, 38, 44);
    static readonly Color InputBg = Color.FromArgb(48, 48, 55);
    static readonly Color Fg = Color.FromArgb(232, 232, 236);
    static readonly Color Muted = Color.FromArgb(150, 150, 162);
    static readonly Color Accent = Color.FromArgb(229, 72, 77);
    static readonly Color ChipBg = Color.FromArgb(58, 58, 68);
    static readonly Color ActiveBg = Color.FromArgb(38, 110, 72);

    readonly AppConfig cfg;
    List<ZenSpace> spaces = new();
    readonly Dictionary<int, Button> accButtons = new();
    CancellationTokenSource? pushCts;
    bool switching, loadingAccTopics, statusBusy;

    // top bar
    readonly Label lblZen = new();
    readonly CheckBox chkTop = new();
    // pages
    readonly Panel pageKeywords = new(), pageAccTopics = new(), pagePush = new();
    readonly List<Button> tabButtons = new();
    // keywords page
    readonly ListBox lstTopics = new();
    readonly TextBox txtNewTopic = new();
    readonly Label lblTopicHeader = new();
    readonly TextBox txtKw = new();
    readonly FlowLayoutPanel chips = new();
    readonly Button btnSuggest = new();
    readonly Dictionary<string, List<string>> suggestions = new(StringComparer.OrdinalIgnoreCase);
    static readonly Color SuggestBg = Color.FromArgb(44, 44, 52);
    static readonly Color SuggestFg = Color.FromArgb(120, 190, 255);
    // account topics page
    readonly ListBox lstAcc = new();
    readonly CheckedListBox clbTopics = new();
    readonly Label lblAccHeader = new();
    // push page
    readonly RadioButton rbRandom = new(), rbAll = new();
    readonly NumericUpDown nudPerTopic = new(), nudMax = new(), nudGroup = new(), nudDelay = new(), nudWait = new();
    readonly CheckedListBox clbPushAcc = new();
    readonly Button btnPush = new(), btnStop = new();
    readonly TextBox txtLog = new();

    readonly System.Windows.Forms.Timer timer = new() { Interval = 2000 };

    public MainForm(string configPath)
    {
        cfg = new AppConfig(configPath);

        Text = "YouTube Feed Tool";
        BackColor = Bg; ForeColor = Fg;
        Font = new Font("Segoe UI", 10f);
        Size = new Size(1180, 760);
        MinimumSize = new Size(900, 560);
        StartPosition = FormStartPosition.CenterScreen;

        BuildTopBar();
        var left = BuildAccountsPanel();
        var right = BuildRightSide();
        Controls.Add(right);
        Controls.Add(left);
        Controls.Add(topBar);
        right.BringToFront();

        LoadSpaces();
        RefreshAll();
        ShowPage(0);

        chkTop.Checked = true;
        timer.Tick += async (_, _) => await UpdateStatusAsync();
        timer.Start();
        Shown += async (_, _) => await UpdateStatusAsync();
    }

    // ================= UI building =================

    readonly FlowLayoutPanel topBar = new();

    void BuildTopBar()
    {
        topBar.Dock = DockStyle.Top; topBar.Height = 48; topBar.Padding = new Padding(10, 8, 10, 0);
        topBar.BackColor = PanelBg; topBar.WrapContents = false;

        lblZen.AutoSize = true; lblZen.Margin = new Padding(0, 6, 18, 0);
        lblZen.Font = new Font(Font, FontStyle.Bold); lblZen.Text = "Zen: checking…";

        var btnStart = MakeButton("Start Zen", 100);
        btnStart.Click += (_, _) => StartZenClicked();
        var btnRouting = MakeButton("⟳ Sync spaces", 130);
        btnRouting.Click += (_, _) => SyncSpaces();
        new ToolTip().SetToolTip(btnRouting, "Pick up spaces you added, deleted or renamed in Zen, and update the routing rules");
        var btnReload = MakeButton("Reload", 80);
        btnReload.Click += (_, _) => { cfg.Load(); LoadSpaces(); RefreshAll(); Log("Reloaded topics.json and Zen spaces."); };

        chkTop.Text = "Always on top"; chkTop.AutoSize = true; chkTop.Margin = new Padding(18, 7, 0, 0);
        chkTop.CheckedChanged += (_, _) => TopMost = chkTop.Checked;

        topBar.Controls.AddRange(new Control[] { lblZen, btnStart, btnRouting, btnReload, chkTop });
    }

    Control BuildAccountsPanel()
    {
        var panel = new Panel { Dock = DockStyle.Left, Width = 352, BackColor = Bg, Padding = new Padding(10, 8, 6, 8) };
        var header = new Label
        {
            Dock = DockStyle.Top, Height = 44, ForeColor = Muted,
            Text = "ACCOUNTS — click to switch Zen space\nright-click for more",
        };
        accFlow.Dock = DockStyle.Fill; accFlow.AutoScroll = true; accFlow.BackColor = Bg;
        RebuildAccountButtons();
        panel.Controls.Add(accFlow);
        panel.Controls.Add(header);
        accFlow.BringToFront();
        return panel;
    }

    readonly FlowLayoutPanel accFlow = new();

    void RebuildAccountButtons()
    {
        accFlow.SuspendLayout();
        foreach (Control c in accFlow.Controls) c.Dispose();
        accFlow.Controls.Clear();
        accButtons.Clear();
        foreach (var a in cfg.Accounts)
        {
            var b = MakeButton($"{a.Acc}  {a.Name}", 160);
            b.Height = 40; b.TextAlign = ContentAlignment.MiddleLeft; b.Margin = new Padding(0, 0, 6, 6);
            b.Tag = a;
            b.Click += async (_, _) => await SwitchToAccount(a);
            var menu = new ContextMenuStrip();
            menu.Items.Add("Switch to this space", null, async (_, _) => await SwitchToAccount(a));
            menu.Items.Add("Open YouTube home in this space", null, async (_, _) => await OpenHome(a));
            menu.Items.Add("Push searches to this account only", null, async (_, _) => await PushAccounts(new[] { a }));
            b.ContextMenuStrip = menu;
            accButtons[a.Acc] = b;
            accFlow.Controls.Add(b);
        }
        accFlow.ResumeLayout();
    }

    Control BuildRightSide()
    {
        var wrap = new Panel { Dock = DockStyle.Fill, Padding = new Padding(6, 8, 10, 10), BackColor = Bg };
        var tabs = new FlowLayoutPanel { Dock = DockStyle.Top, Height = 42, BackColor = Bg, WrapContents = false };
        string[] names = { "Keywords", "Account topics", "Push searches" };
        for (int i = 0; i < names.Length; i++)
        {
            int idx = i;
            var b = MakeButton(names[i], 150);
            b.Click += (_, _) => ShowPage(idx);
            tabButtons.Add(b);
            tabs.Controls.Add(b);
        }
        var host = new Panel { Dock = DockStyle.Fill, BackColor = PanelBg, Padding = new Padding(12) };
        foreach (var p in new[] { pageKeywords, pageAccTopics, pagePush }) { p.Dock = DockStyle.Fill; p.BackColor = PanelBg; host.Controls.Add(p); }
        BuildKeywordsPage(); BuildAccTopicsPage(); BuildPushPage();
        wrap.Controls.Add(host);
        wrap.Controls.Add(tabs);
        host.BringToFront();
        return wrap;
    }

    void BuildKeywordsPage()
    {
        // left: topics
        var left = new Panel { Dock = DockStyle.Left, Width = 250, Padding = new Padding(0, 0, 12, 0) };
        var lbl = new Label { Dock = DockStyle.Top, Height = 26, Text = "TOPICS", ForeColor = Muted };
        StyleList(lstTopics); lstTopics.Dock = DockStyle.Fill; lstTopics.IntegralHeight = false;
        lstTopics.SelectedIndexChanged += (_, _) => RefreshChips();
        var bottom = new Panel { Dock = DockStyle.Bottom, Height = 80, Padding = new Padding(0, 8, 0, 0) };
        StyleInput(txtNewTopic); txtNewTopic.Dock = DockStyle.Top; txtNewTopic.PlaceholderText = "New topic name";
        txtNewTopic.KeyDown += (_, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; AddTopic(); } };
        var row = new FlowLayoutPanel { Dock = DockStyle.Bottom, Height = 38, WrapContents = false };
        var bAdd = MakeButton("Add topic", 110); bAdd.Click += (_, _) => AddTopic();
        var bDel = MakeButton("Delete topic", 118); bDel.Click += (_, _) => DeleteTopic();
        row.Controls.AddRange(new Control[] { bAdd, bDel });
        bottom.Controls.Add(row); bottom.Controls.Add(txtNewTopic);
        left.Controls.Add(lstTopics); left.Controls.Add(bottom); left.Controls.Add(lbl);
        lstTopics.BringToFront();

        // right: keyword chips
        var right = new Panel { Dock = DockStyle.Fill };
        lblTopicHeader.Dock = DockStyle.Top; lblTopicHeader.Height = 52; lblTopicHeader.ForeColor = Muted;
        var inputRow = new Panel { Dock = DockStyle.Top, Height = 40, Padding = new Padding(0, 0, 0, 6) };
        StyleInput(txtKw); txtKw.Dock = DockStyle.Fill;
        txtKw.PlaceholderText = "Type a keyword and press Enter (use commas to add several at once)";
        txtKw.KeyDown += (_, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; AddKeywords(); } };
        var bAddKw = MakeButton("Add", 80); bAddKw.Dock = DockStyle.Right; bAddKw.Click += (_, _) => AddKeywords();
        btnSuggest.Text = "✨ Suggest trending"; StyleButton(btnSuggest, 160); btnSuggest.Dock = DockStyle.Right;
        btnSuggest.ForeColor = SuggestFg;
        btnSuggest.Click += async (_, _) => await SuggestClicked();
        new ToolTip().SetToolTip(btnSuggest, "Fetch what people are searching on YouTube now for this topic");
        inputRow.Controls.Add(txtKw); inputRow.Controls.Add(bAddKw); inputRow.Controls.Add(btnSuggest);
        chips.Dock = DockStyle.Fill; chips.BackColor = PanelBg; chips.Padding = new Padding(0, 6, 0, 0);
        // vertical scrolling only
        chips.AutoScroll = false; chips.HorizontalScroll.Maximum = 0; chips.HorizontalScroll.Visible = false;
        chips.VerticalScroll.Visible = true; chips.AutoScroll = true;
        right.Controls.Add(chips); right.Controls.Add(inputRow); right.Controls.Add(lblTopicHeader);
        chips.BringToFront();

        pageKeywords.Controls.Add(right); pageKeywords.Controls.Add(left);
        right.BringToFront();
    }

    void BuildAccTopicsPage()
    {
        var left = new Panel { Dock = DockStyle.Left, Width = 250, Padding = new Padding(0, 0, 12, 0) };
        var lbl = new Label { Dock = DockStyle.Top, Height = 26, Text = "ACCOUNTS", ForeColor = Muted };
        StyleList(lstAcc); lstAcc.Dock = DockStyle.Fill; lstAcc.IntegralHeight = false;
        lstAcc.SelectedIndexChanged += (_, _) => RefreshAccTopics();
        left.Controls.Add(lstAcc); left.Controls.Add(lbl); lstAcc.BringToFront();

        var right = new Panel { Dock = DockStyle.Fill };
        lblAccHeader.Dock = DockStyle.Top; lblAccHeader.Height = 52; lblAccHeader.ForeColor = Muted;
        StyleList(clbTopics); clbTopics.Dock = DockStyle.Fill; clbTopics.CheckOnClick = true; clbTopics.IntegralHeight = false;
        clbTopics.ItemCheck += (_, _) => { if (!loadingAccTopics) BeginInvoke(SaveAccTopics); };
        right.Controls.Add(clbTopics); right.Controls.Add(lblAccHeader); clbTopics.BringToFront();

        pageAccTopics.Controls.Add(right); pageAccTopics.Controls.Add(left);
        right.BringToFront();
    }

    void BuildPushPage()
    {
        var opts = new FlowLayoutPanel { Dock = DockStyle.Top, Height = 190, FlowDirection = FlowDirection.TopDown, WrapContents = false };

        rbRandom.Text = "Random: pick"; rbRandom.AutoSize = true; rbRandom.Checked = true;
        SetupNud(nudPerTopic, 1, 5, 1);
        var row1 = Row(rbRandom, nudPerTopic, new Label { Text = "search(es) from each topic of each account", AutoSize = true, Margin = new Padding(4, 6, 0, 0) });

        rbAll.Text = "Use every keyword once, dealt randomly across the accounts that have its topic — max"; rbAll.AutoSize = true;
        SetupNud(nudMax, 1, 20, 6);
        var row2 = Row(rbAll, nudMax, new Label { Text = "tabs per account", AutoSize = true, Margin = new Padding(4, 6, 0, 0) });

        // the two radio buttons live in different rows, so Windows doesn't group them - link them here
        rbRandom.CheckedChanged += (_, _) => { if (rbRandom.Checked) rbAll.Checked = false; };
        rbAll.CheckedChanged += (_, _) => { if (rbAll.Checked) rbRandom.Checked = false; };
        // clicking a mode's number box selects that mode
        nudPerTopic.Enter += (_, _) => rbRandom.Checked = true;
        nudMax.Enter += (_, _) => rbAll.Checked = true;

        SetupNud(nudGroup, 1, 21, 7); SetupNud(nudDelay, 1, 30, 3); SetupNud(nudWait, 0, 300, 45);
        var row3 = Row(new Label { Text = "Groups of", AutoSize = true, Margin = new Padding(0, 6, 4, 0) }, nudGroup,
                       new Label { Text = "accounts,", AutoSize = true, Margin = new Padding(4, 6, 12, 0) }, nudDelay,
                       new Label { Text = "s between accounts,", AutoSize = true, Margin = new Padding(4, 6, 12, 0) }, nudWait,
                       new Label { Text = "s between groups", AutoSize = true, Margin = new Padding(4, 6, 0, 0) });

        var bPreview = MakeButton("Preview", 100); bPreview.Click += (_, _) => PreviewPlan();
        btnPush.Text = "Push to Zen"; StyleButton(btnPush, 130); btnPush.BackColor = Accent;
        btnPush.Click += async (_, _) => await PushAccounts(CheckedPushAccounts());
        btnStop.Text = "Stop"; StyleButton(btnStop, 80); btnStop.Enabled = false;
        btnStop.Click += (_, _) => pushCts?.Cancel();
        var row4 = Row(bPreview, btnPush, btnStop);
        row4.Margin = new Padding(0, 8, 0, 0);
        opts.Controls.AddRange(new Control[] { row1, row2, row3, row4 });

        var accSide = new Panel { Dock = DockStyle.Left, Width = 250, Padding = new Padding(0, 6, 12, 0) };
        var accLbl = new Label { Dock = DockStyle.Top, Height = 24, Text = "PUSH TO", ForeColor = Muted };
        StyleList(clbPushAcc); clbPushAcc.Dock = DockStyle.Fill; clbPushAcc.CheckOnClick = true; clbPushAcc.IntegralHeight = false;
        var accBtns = new FlowLayoutPanel { Dock = DockStyle.Bottom, Height = 40, WrapContents = false };
        var bAll = MakeButton("All", 70); bAll.Click += (_, _) => SetAllPush(true);
        var bNone = MakeButton("None", 70); bNone.Click += (_, _) => SetAllPush(false);
        accBtns.Controls.AddRange(new Control[] { bAll, bNone });
        accSide.Controls.Add(clbPushAcc); accSide.Controls.Add(accBtns); accSide.Controls.Add(accLbl); clbPushAcc.BringToFront();

        txtLog.Multiline = true; txtLog.ReadOnly = true; txtLog.ScrollBars = ScrollBars.Vertical; txtLog.Dock = DockStyle.Fill;
        txtLog.BackColor = Color.FromArgb(22, 22, 26); txtLog.ForeColor = Fg; txtLog.BorderStyle = BorderStyle.None;
        txtLog.Font = new Font("Consolas", 9.5f);
        var logWrap = new Panel { Dock = DockStyle.Fill, Padding = new Padding(0, 6, 0, 0) };
        logWrap.Controls.Add(txtLog);

        pagePush.Controls.Add(logWrap); pagePush.Controls.Add(accSide); pagePush.Controls.Add(opts);
        logWrap.BringToFront();
    }

    // ================= helpers: styling =================

    Button MakeButton(string text, int width) { var b = new Button { Text = text }; StyleButton(b, width); return b; }

    void StyleButton(Button b, int width)
    {
        b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderSize = 0;
        b.BackColor = ChipBg; b.ForeColor = Fg; b.Width = width; b.Height = 32;
        b.Cursor = Cursors.Hand; b.Margin = new Padding(0, 0, 6, 0); b.UseVisualStyleBackColor = false;
    }

    static void StyleList(ListBox l) { l.BackColor = InputBg; l.ForeColor = Fg; l.BorderStyle = BorderStyle.None; }
    static void StyleInput(TextBox t) { t.BackColor = InputBg; t.ForeColor = Fg; t.BorderStyle = BorderStyle.FixedSingle; }

    static void SetupNud(NumericUpDown n, int min, int max, int val)
    {
        n.Minimum = min; n.Maximum = max; n.Value = val; n.Width = 60;
        n.BackColor = InputBg; n.ForeColor = Fg; n.BorderStyle = BorderStyle.FixedSingle; n.Margin = new Padding(4, 3, 0, 0);
    }

    static FlowLayoutPanel Row(params Control[] cs)
    {
        var r = new FlowLayoutPanel { AutoSize = true, WrapContents = false, Margin = new Padding(0, 0, 0, 6) };
        r.Controls.AddRange(cs);
        return r;
    }

    void ShowPage(int i)
    {
        var pages = new[] { pageKeywords, pageAccTopics, pagePush };
        for (int k = 0; k < pages.Length; k++)
        {
            pages[k].Visible = k == i;
            tabButtons[k].BackColor = k == i ? Accent : ChipBg;
        }
    }

    void Log(string s)
    {
        txtLog.AppendText($"[{DateTime.Now:HH:mm:ss}] {s}{Environment.NewLine}");
    }

    // ================= data refresh =================

    void RefreshAll()
    {
        RefreshTopicsList();
        var accSel = lstAcc.SelectedIndex;
        lstAcc.Items.Clear(); clbPushAcc.Items.Clear();
        foreach (var a in cfg.Accounts) { lstAcc.Items.Add(a); clbPushAcc.Items.Add(a, true); }
        lstAcc.SelectedIndex = accSel >= 0 && accSel < lstAcc.Items.Count ? accSel : (lstAcc.Items.Count > 0 ? 0 : -1);
        foreach (var a in cfg.Accounts)
            if (accButtons.TryGetValue(a.Acc, out var b))
                new ToolTip().SetToolTip(b, string.Join("  ·  ", a.Topics));
    }

    void RefreshTopicsList(string? select = null)
    {
        var current = select ?? SelectedTopic()?.Name;
        lstTopics.Items.Clear();
        foreach (var t in cfg.Topics) lstTopics.Items.Add($"{t.Name}   ({t.Keywords.Count})");
        int idx = current == null ? 0 : cfg.Topics.FindIndex(t => t.Name == current);
        lstTopics.SelectedIndex = cfg.Topics.Count == 0 ? -1 : Math.Max(0, idx);
        RefreshChips();
    }

    Topic? SelectedTopic() =>
        lstTopics.SelectedIndex >= 0 && lstTopics.SelectedIndex < cfg.Topics.Count ? cfg.Topics[lstTopics.SelectedIndex] : null;

    void RefreshChips()
    {
        chips.SuspendLayout();
        foreach (Control c in chips.Controls) c.Dispose();
        chips.Controls.Clear();
        var t = SelectedTopic();
        if (t == null) { lblTopicHeader.Text = "Add a topic on the left."; chips.ResumeLayout(); return; }

        var users = cfg.AccountsUsing(t.Name).Select(a => a.Acc.ToString()).ToList();
        lblTopicHeader.Text = $"{t.Name}  —  {t.Keywords.Count} keywords\n" +
                              (users.Count == 0 ? "Not used by any account yet (assign it in Account topics)" : "Used by accounts: " + string.Join(", ", users));
        foreach (var kw in t.Keywords) chips.Controls.Add(MakeChip(t, kw));

        // trending suggestions (not yet added) under the keywords
        if (suggestions.TryGetValue(t.Name, out var sugg))
        {
            sugg.RemoveAll(s => t.Keywords.Contains(s, StringComparer.OrdinalIgnoreCase));
            if (chips.Controls.Count > 0) chips.SetFlowBreak(chips.Controls[^1], true);
            var head = new FlowLayoutPanel { AutoSize = true, WrapContents = false, Margin = new Padding(0, 14, 0, 8) };
            head.Controls.Add(new Label
            {
                Text = sugg.Count == 0 ? "TRENDING — no new suggestions" : $"TRENDING ON YOUTUBE — {sugg.Count} ideas, click to add",
                AutoSize = true, ForeColor = SuggestFg, Margin = new Padding(0, 6, 12, 0),
            });
            if (sugg.Count > 0)
            {
                var all = MakeButton("Add all", 80); all.Height = 28;
                all.Click += (_, _) => AddSuggestions(t, sugg.ToList());
                head.Controls.Add(all);
            }
            var clear = MakeButton("Clear", 70); clear.Height = 28;
            clear.Click += (_, _) => { suggestions.Remove(t.Name); RefreshChips(); };
            head.Controls.Add(clear);
            chips.Controls.Add(head);
            chips.SetFlowBreak(head, true);
            foreach (var s in sugg) chips.Controls.Add(MakeSuggestionChip(t, s));
        }
        chips.ResumeLayout();
    }

    Control MakeSuggestionChip(Topic t, string kw)
    {
        var chip = new Label
        {
            Text = "+  " + kw, AutoSize = true, BackColor = SuggestBg, ForeColor = SuggestFg, Cursor = Cursors.Hand,
            Padding = new Padding(8, 6, 8, 6), Margin = new Padding(0, 0, 8, 8),
        };
        chip.MouseEnter += (_, _) => chip.BackColor = ChipBg;
        chip.MouseLeave += (_, _) => chip.BackColor = SuggestBg;
        chip.Click += (_, _) => AddSuggestions(t, new List<string> { kw });
        return chip;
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

    async Task SuggestClicked()
    {
        var t = SelectedTopic();
        if (t == null || !btnSuggest.Enabled) return;
        btnSuggest.Enabled = false; btnSuggest.Text = "Searching…";
        try
        {
            var list = await Suggest.ForTopic(t);
            suggestions[t.Name] = list;
            if (SelectedTopic() == t) RefreshChips();
            Log(list.Count == 0 ? $"No new suggestions for {t.Name} (check the internet connection)." : $"{list.Count} trending ideas for {t.Name}");
        }
        catch (Exception ex) { Log("Suggest failed: " + ex.Message); }
        finally { btnSuggest.Enabled = true; btnSuggest.Text = "✨ Suggest trending"; }
    }

    Control MakeChip(Topic t, string kw)
    {
        var chip = new FlowLayoutPanel
        {
            AutoSize = true, WrapContents = false, BackColor = ChipBg,
            Padding = new Padding(8, 4, 4, 4), Margin = new Padding(0, 0, 8, 8),
        };
        var text = new Label { Text = kw, AutoSize = true, ForeColor = Fg, Margin = new Padding(0, 2, 4, 0) };
        var x = new Label { Text = "✕", AutoSize = true, ForeColor = Muted, Cursor = Cursors.Hand, Margin = new Padding(2, 2, 2, 0) };
        x.MouseEnter += (_, _) => x.ForeColor = Accent;
        x.MouseLeave += (_, _) => x.ForeColor = Muted;
        x.Click += (_, _) =>
        {
            t.Keywords.Remove(kw); Save();
            RefreshTopicsList(t.Name);
            Log($"Removed \"{kw}\" from {t.Name}");
        };
        new ToolTip().SetToolTip(x, "Remove");
        chip.Controls.Add(text); chip.Controls.Add(x);
        return chip;
    }

    void RefreshAccTopics()
    {
        loadingAccTopics = true;
        clbTopics.Items.Clear();
        if (lstAcc.SelectedItem is Account a)
        {
            foreach (var t in cfg.Topics) clbTopics.Items.Add(t.Name, a.Topics.Contains(t.Name, StringComparer.OrdinalIgnoreCase));
            lblAccHeader.Text = $"{a.Acc}. {a.Name}  —  {a.Topics.Count} topics\nTick the topics this account should be trained on.";
        }
        loadingAccTopics = false;
    }

    void SaveAccTopics()
    {
        if (lstAcc.SelectedItem is not Account a) return;
        a.Topics = clbTopics.CheckedItems.Cast<string>().ToList();
        Save();
        lblAccHeader.Text = $"{a.Acc}. {a.Name}  —  {a.Topics.Count} topics\nTick the topics this account should be trained on.";
        if (accButtons.TryGetValue(a.Acc, out var b)) new ToolTip().SetToolTip(b, string.Join("  ·  ", a.Topics));
        RefreshChips();
    }

    void Save()
    {
        try { cfg.Save(); }
        catch (Exception ex) { MessageBox.Show(this, "Could not save topics.json:\n" + ex.Message, Text); }
    }

    // ================= keyword / topic editing =================

    void AddKeywords()
    {
        var t = SelectedTopic();
        if (t == null) return;
        var parts = txtKw.Text.Split(new[] { ',', ';', '\n', '\r' }, StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        int added = 0;
        foreach (var p in parts)
            if (!t.Keywords.Contains(p, StringComparer.OrdinalIgnoreCase)) { t.Keywords.Add(p); added++; }
        txtKw.Clear();
        if (added == 0) return;
        Save();
        RefreshTopicsList(t.Name);
        Log($"Added {added} keyword(s) to {t.Name}");
    }

    void AddTopic()
    {
        var name = txtNewTopic.Text.Trim();
        if (name.Length == 0) return;
        if (cfg.GetTopic(name) != null) { MessageBox.Show(this, $"Topic \"{name}\" already exists.", Text); return; }
        cfg.Topics.Add(new Topic { Name = name });
        txtNewTopic.Clear();
        Save();
        RefreshTopicsList(name);
        RefreshAccTopics();
        txtKw.Focus();
        Log($"Added topic {name}");
    }

    void DeleteTopic()
    {
        var t = SelectedTopic();
        if (t == null) return;
        var users = cfg.AccountsUsing(t.Name).ToList();
        var msg = $"Delete topic \"{t.Name}\" and its {t.Keywords.Count} keywords?" +
                  (users.Count > 0 ? $"\n\nIt will also be removed from accounts: {string.Join(", ", users.Select(u => u.Acc))}" : "");
        if (MessageBox.Show(this, msg, Text, MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes) return;
        cfg.Topics.Remove(t);
        foreach (var a in users) a.Topics.RemoveAll(x => x.Equals(t.Name, StringComparison.OrdinalIgnoreCase));
        Save();
        RefreshAll();
        RefreshAccTopics();
        Log($"Deleted topic {t.Name}");
    }

    // ================= Zen =================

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

    /// <summary>Makes the account list match Zen's spaces: picks up added, deleted and renamed
    /// spaces, then updates the routing rules (Zen must be closed for that part).</summary>
    void SyncSpaces()
    {
        LoadSpaces();
        if (spaces.Count == 0)
        {
            MessageBox.Show(this, "Could not read any Zen spaces. If you just created one, wait ~15 seconds (Zen saves its spaces periodically) and try again.", Text);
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
                a.Name = sp.Name; changed = true;
            }
        }

        // accounts whose space is gone
        var gone = cfg.Accounts.Where(a => a.Space.Length == 0 || !matched.Contains(a.Space)).ToList();
        if (gone.Count > 0)
        {
            var names = string.Join("\n", gone.Select(g => $"  {g.Acc}. {g.Name}"));
            if (MessageBox.Show(this, $"These accounts have no Zen space any more:\n\n{names}\n\nRemove them from the tool? (Only the account and its topic ticks are removed - keywords stay.)",
                    Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes)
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
                Name = sp.Name, Space = sp.Uuid,
            };
            cfg.Accounts.Add(a); added.Add(a);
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
        MessageBox.Show(this, string.Join("\n", report) +
            (added.Count > 0 ? "\n\nNew accounts have no topics yet - tick them in the Account topics tab." : ""), Text);

        if (added.Count > 0)
        {
            ShowPage(1);
            lstAcc.SelectedItem = added[0];
        }
    }

    async Task UpdateStatusAsync()
    {
        if (statusBusy) return;
        statusBusy = true;
        try
        {
            var state = await Task.Run(Zen.GetState);
            var active = state == ZenState.NotRunning ? null : Zen.GetActiveSpace(cfg.ZenProfile);
            (lblZen.Text, lblZen.ForeColor) = state switch
            {
                ZenState.RunningOk => ("● Zen ready", Color.FromArgb(90, 200, 120)),
                ZenState.RunningNoRemote => ("● Zen opened by portable launcher — close it, then Start Zen here", Color.FromArgb(240, 180, 60)),
                _ => ("● Zen not running", Muted),
            };
            if (spaces.Count == 0) LoadSpaces();
            var activeName = spaces.FirstOrDefault(s => s.Uuid == active)?.Name;
            foreach (var a in cfg.Accounts)
                if (accButtons.TryGetValue(a.Acc, out var b))
                    b.BackColor = a.Name.Equals(activeName, StringComparison.OrdinalIgnoreCase) ? ActiveBg : ChipBg;
        }
        catch { }
        finally { statusBusy = false; }
    }

    void StartZenClicked()
    {
        switch (Zen.GetState())
        {
            case ZenState.RunningOk: Log("Zen is already running."); return;
            case ZenState.RunningNoRemote:
                MessageBox.Show(this, "Zen was opened with the portable launcher, which ignores tabs sent from this tool.\n\nClose Zen completely, then press Start Zen here.", Text);
                return;
        }
        Zen.Start(cfg.ZenExe, cfg.ZenProfile);
        Log("Starting Zen…");
    }

    /// <summary>Makes sure Zen accepts tabs from us; starts it if closed.</summary>
    async Task<bool> EnsureZenReady(CancellationToken ct = default)
    {
        if (Zen.RoutingRuleCount(cfg.ZenProfile) == 0)
        {
            MessageBox.Show(this, "No routing rules yet. Close Zen and press \"Sync spaces\" first.", Text);
            return false;
        }
        switch (Zen.GetState())
        {
            case ZenState.RunningOk: return true;
            case ZenState.RunningNoRemote:
                MessageBox.Show(this, "Zen was opened with the portable launcher, which ignores tabs sent from this tool.\n\nClose Zen completely and try again — the tool will start Zen itself.", Text);
                return false;
            default:
                Log("Zen is not running — starting it (20 s)…");
                Zen.Start(cfg.ZenExe, cfg.ZenProfile);
                await Task.Delay(20000, ct);
                return true;
        }
    }

    async Task SwitchToAccount(Account a)
    {
        if (switching) return;
        if (Zen.GetState() == ZenState.NotRunning) { Log("Zen is not running."); return; }
        var sp = SpaceFor(a);
        if (sp == null) { MessageBox.Show(this, $"No Zen space named \"{a.Name}\".", Text); return; }
        switching = true;
        var b = accButtons[a.Acc];
        var oldText = b.Text; b.Text = $"{a.Acc}  {a.Name}  …";
        try
        {
            var ok = await Zen.SwitchTo(cfg.ZenProfile, spaces, sp.Uuid);
            if (!ok) Log($"Could not confirm the switch to {a.Name}. Try again, or open the space from Zen.");
        }
        finally { b.Text = oldText; switching = false; await UpdateStatusAsync(); }
    }

    async Task OpenHome(Account a)
    {
        if (!await EnsureZenReady()) return;
        Zen.OpenTabs(cfg.ZenExe, cfg.ZenProfile, new[] { Zen.HomeUrl(a.Acc) });
        Log($"Opened YouTube home in {a.Name}'s space");
    }

    // ================= push =================

    List<Account> CheckedPushAccounts() => clbPushAcc.CheckedItems.Cast<Account>().ToList();

    void SetAllPush(bool on) { for (int i = 0; i < clbPushAcc.Items.Count; i++) clbPushAcc.SetItemChecked(i, on); }

    List<PlannedAccount> BuildPlan(IEnumerable<Account> accounts) =>
        rbAll.Checked ? Planner.SpreadAll(cfg, accounts, (int)nudMax.Value)
                      : Planner.RandomPerTopic(cfg, accounts, (int)nudPerTopic.Value);

    void PreviewPlan()
    {
        var plan = BuildPlan(CheckedPushAccounts());
        var sb = new StringBuilder();
        sb.AppendLine($"Preview: {plan.Sum(p => p.Searches.Count)} tabs for {plan.Count} accounts (a new random pick each time)");
        foreach (var p in plan)
        {
            sb.AppendLine($"  {p.Account.Acc,2} {p.Account.Name}");
            foreach (var s in p.Searches) sb.AppendLine($"       [{s.Topic}] {s.Keyword}");
        }
        Log(sb.ToString().TrimEnd());
    }

    async Task PushAccounts(IEnumerable<Account> accounts)
    {
        var plan = BuildPlan(accounts).Where(p => p.Searches.Count > 0).ToList();
        if (plan.Count == 0) { Log("Nothing to push — no accounts selected, or their topics have no keywords."); return; }
        if (pushCts != null) { Log("A push is already running."); return; }

        ShowPage(2);
        pushCts = new CancellationTokenSource();
        var ct = pushCts.Token;
        btnPush.Enabled = false; btnStop.Enabled = true;
        int group = (int)nudGroup.Value, delay = (int)nudDelay.Value * 1000, wait = (int)nudWait.Value * 1000;
        try
        {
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
            Log("Done. Each account's tabs are in its own space.");
        }
        catch (OperationCanceledException) { Log("Stopped."); }
        catch (Exception ex) { Log("Error: " + ex.Message); }
        finally
        {
            pushCts.Dispose(); pushCts = null;
            btnPush.Enabled = true; btnStop.Enabled = false;
        }
    }
}
