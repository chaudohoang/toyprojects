using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;

namespace YtFeedTool;

/// <summary>Non-modal preview of a push: one card per account with its searches.
/// "New pick" re-rolls; "Push this pick" pushes exactly what is shown.</summary>
sealed class PreviewWindow : Window
{
    readonly Func<List<PlannedAccount>> pick;
    readonly Func<List<PlannedAccount>, Task> push;
    readonly TextBlock summary = new() { FontSize = 14, FontWeight = FontWeights.SemiBold, VerticalAlignment = VerticalAlignment.Center };
    readonly WrapPanel cards = new() { Margin = new Thickness(10, 0, 0, 10) };
    readonly Button btnPush;
    List<PlannedAccount> plan = new();

    // Same topic, same colour on every card, so a topic is easy to follow across accounts.
    static readonly Brush[] TopicColors = new[]
    { "#22B8CF", "#B197FC", "#FFA94D", "#69DB7C", "#FF8787", "#FFD43B", "#74C0FC", "#F783AC", "#63E6BE", "#E599F7" }
        .Select(c => (Brush)new BrushConverter().ConvertFromString(c)!).ToArray();
    readonly Dictionary<string, Brush> topicBrush = new();

    public PreviewWindow(Func<List<PlannedAccount>> pick, Func<List<PlannedAccount>, Task> push)
    {
        this.pick = pick;
        this.push = push;
        Title = "Push preview · YouTube Feed Tool";
        Width = 1000; Height = 680; MinWidth = 420; MinHeight = 300;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        SetResourceReference(BackgroundProperty, "Bg");
        SetResourceReference(ForegroundProperty, "Fg");
        FontFamily = new FontFamily("Segoe UI");
        FontSize = 12.5;
        var exe = Environment.ProcessPath;
        if (exe != null)
            try { Icon = System.Windows.Interop.Imaging.CreateBitmapSourceFromHIcon(
                      System.Drawing.Icon.ExtractAssociatedIcon(exe)!.Handle, Int32Rect.Empty,
                      System.Windows.Media.Imaging.BitmapSizeOptions.FromEmptyOptions()); } catch { }

        var reroll = new Button { Content = "↻  New pick", ToolTip = "Another random pick (same settings)" };
        reroll.Click += (_, _) => Show(this.pick());
        btnPush = new Button { Content = "▶  Push this pick", Padding = new Thickness(18, 4, 18, 4),
                               ToolTip = "Push exactly the searches shown here" };
        btnPush.SetResourceReference(StyleProperty, "PrimaryButton");
        btnPush.Click += async (_, _) =>
        {
            btnPush.IsEnabled = false;
            try { await this.push(plan); } finally { btnPush.IsEnabled = true; }
        };
        var copy = new Button { Content = "Copy", ToolTip = "Copy the list as text" };
        copy.Click += (_, _) => { try { Clipboard.SetText(AsText()); } catch { } };

        var bar = new DockPanel { Margin = new Thickness(14, 12, 10, 10), LastChildFill = true };
        var buttons = new StackPanel { Orientation = Orientation.Horizontal };
        buttons.Children.Add(reroll);
        buttons.Children.Add(copy);
        buttons.Children.Add(btnPush);
        DockPanel.SetDock(buttons, Dock.Right);
        bar.Children.Add(buttons);
        bar.Children.Add(summary);

        var root = new DockPanel();
        DockPanel.SetDock(bar, Dock.Top);
        root.Children.Add(bar);
        root.Children.Add(new ScrollViewer { Content = cards, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        Content = root;
    }

    public void Show(List<PlannedAccount> newPlan)
    {
        plan = newPlan;
        int tabs = plan.Sum(p => p.Searches.Count);
        summary.Text = $"{tabs} tabs for {plan.Count} accounts";
        cards.Children.Clear();
        foreach (var p in plan) cards.Children.Add(Card(p));
        btnPush.IsEnabled = tabs > 0;
        if (!IsVisible) Show();
        if (WindowState == WindowState.Minimized) WindowState = WindowState.Normal;
        Activate();
    }

    Border Card(PlannedAccount p)
    {
        var stack = new StackPanel();
        var head = new TextBlock { Margin = new Thickness(0, 0, 0, 6), FontSize = 13.5, TextTrimming = TextTrimming.CharacterEllipsis };
        head.Inlines.Add(new Run($"{p.Account.Acc}  ") { Foreground = Brush("#9AA0AA") });
        head.Inlines.Add(new Run(p.Account.Name) { FontWeight = FontWeights.SemiBold });
        head.Inlines.Add(new Run($"   {p.Searches.Count}") { Foreground = Brush("#9AA0AA"), FontSize = 11.5 });
        stack.Children.Add(head);

        if (p.Searches.Count == 0)
            stack.Children.Add(new TextBlock { Text = "nothing: no topics, or no keywords", Foreground = Brush("#9AA0AA") });
        foreach (var (topic, kw) in p.Searches)
        {
            var line = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 1, 0, 2) };
            line.Inlines.Add(new Run(topic + "  ") { Foreground = ColorFor(topic), FontSize = 11.5, FontWeight = FontWeights.SemiBold });
            line.Inlines.Add(new Run(kw));
            stack.Children.Add(line);
        }

        var b = new Border { Width = 300, Margin = new Thickness(0, 0, 10, 10), Child = stack };
        b.SetResourceReference(StyleProperty, "Section");
        return b;
    }

    Brush ColorFor(string topic)
    {
        if (!topicBrush.TryGetValue(topic, out var br))
            topicBrush[topic] = br = TopicColors[topicBrush.Count % TopicColors.Length];
        return br;
    }

    static Brush Brush(string hex) => (Brush)new BrushConverter().ConvertFromString(hex)!;

    string AsText() => string.Join(Environment.NewLine, plan.Select(p =>
        $"{p.Account.Acc} {p.Account.Name}" + Environment.NewLine +
        string.Join(Environment.NewLine, p.Searches.Select(s => $"    [{s.Topic}] {s.Keyword}"))));
}
