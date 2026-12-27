using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using LibVLCSharp.Shared;
using LibVLCSharp.WinForms;
using Microsoft.VisualBasic.FileIO;

namespace VideoBrowser
{
    sealed class VideoItem
    {
        public string Path;
        public string Display;
        public long Size;
        public DateTime Modified;
        public DateTime Created; // when the file landed on this disk (a copy keeps Modified, not Created)
    }

    enum SortKey { Name, Modified, Created, Size }

    sealed class MainForm : Form
    {
        static readonly HashSet<string> VideoExt = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            ".mp4", ".m4v", ".mkv", ".avi", ".ts", ".m2ts", ".mts", ".mov", ".wmv", ".asf", ".flv", ".f4v",
            ".webm", ".mpg", ".mpeg", ".mpe", ".m2v", ".vob", ".3gp", ".3g2", ".rm", ".rmvb", ".divx",
            ".ogv", ".ogm", ".dv", ".mxf", ".tp", ".trp",
        };

        // ---- colors
        static readonly Color BgDark = Color.FromArgb(24, 24, 24);
        static readonly Color BgPanel = Color.FromArgb(32, 32, 32);
        static readonly Color BgInput = Color.FromArgb(45, 45, 45);
        static readonly Color Fg = Color.FromArgb(225, 225, 225);
        static readonly Color FgDim = Color.FromArgb(140, 140, 140);
        static readonly Color Accent = Color.FromArgb(0, 150, 255);

        // ---- state
        readonly Settings _settings = Settings.Load();
        readonly List<VideoItem> _all = new List<VideoItem>();
        List<VideoItem> _view = new List<VideoItem>();
        VideoItem _playing;
        readonly List<string> _folders = new List<string>();
        int _scanToken;
        bool _inDialog, _endPending;
        bool _muted;

        // ---- player
        readonly LibVLC _libVLC;
        readonly MediaPlayer _mp;
        readonly SeekPreview _preview;

        // ---- UI
        readonly MenuStrip _menu = new MenuStrip();
        readonly SplitContainer _split = new SplitContainer();
        readonly VideoView _video = new VideoView();
        readonly Label _overlay = new Label();
        readonly Panel _controls = new Panel();
        readonly SeekBar _seek = new SeekBar();
        readonly SeekBar _volume = new SeekBar();
        readonly Label _time = new Label();
        readonly Button _btnPlay, _btnMute;
        readonly ListView _list = new ListView();
        readonly TextBox _filter = new TextBox();
        readonly Label _folderLabel = new Label();
        readonly Label _countLabel = new Label();
        readonly StatusStrip _status = new StatusStrip();
        readonly ToolStripStatusLabel _statusState = new ToolStripStatusLabel();
        readonly ToolStripStatusLabel _statusInfo = new ToolStripStatusLabel();
        readonly System.Windows.Forms.Timer _timer = new System.Windows.Forms.Timer { Interval = 250 };
        ToolStripMenuItem _miRecursive, _miConfirm, _miAutoNext;

        // ---- fullscreen
        bool _fullscreen;
        FormWindowState _prevState;
        Rectangle _prevBounds;
        readonly System.Windows.Forms.Timer _fsTimer = new System.Windows.Forms.Timer { Interval = 50 };

        public MainForm(string startFolder)
        {
            Text = "Video Browser";
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            BackColor = BgDark;
            ForeColor = Fg;
            Font = new Font("Segoe UI", 9f);
            KeyPreview = true;
            AllowDrop = true;
            StartPosition = FormStartPosition.Manual;
            Bounds = _settings.WindowBounds;
            if (!Screen.AllScreens.Any(s => s.WorkingArea.IntersectsWith(Bounds)))
            {
                StartPosition = FormStartPosition.CenterScreen;
                Size = new Size(1400, 850);
            }
            MinimumSize = new Size(700, 400);

            Core.Initialize();
            _libVLC = new LibVLC("--no-video-title-show");
            _mp = new MediaPlayer(_libVLC) { EnableKeyInput = false, EnableMouseInput = false };
            _mp.EndReached += (s, e) => BeginInvoke((Action)OnEndReached);
            _mp.Playing += (s, e) => BeginInvoke((Action)ApplyAudio);
            _mp.EncounteredError += (s, e) => BeginInvoke((Action)(() => SetStatus("Error: cannot play this file")));
            _preview = new SeekPreview(this);

            // ---------- menu
            BuildMenu();

            // ---------- video area (left)
            _video.Dock = DockStyle.Fill;
            _video.BackColor = Color.Black;
            _video.MediaPlayer = _mp;
            // Click = play/pause (like MPC). The first click of a double-click already toggled,
            // so the double-click toggles back before switching fullscreen — net: no pause change.
            bool clickToggled = false;
            _video.MouseClick += (s, e) =>
            {
                if (e.Button != MouseButtons.Left) return;
                var st = _mp.State;
                clickToggled = st == VLCState.Playing || st == VLCState.Paused;
                if (clickToggled) _mp.Pause();
                _list.Focus();
            };
            _video.DoubleClick += (s, e) =>
            {
                if (clickToggled) { _mp.Pause(); clickToggled = false; }
                ToggleFullscreen();
            };

            _overlay.Dock = DockStyle.Fill;
            _overlay.TextAlign = ContentAlignment.MiddleCenter;
            _overlay.ForeColor = FgDim;
            _overlay.BackColor = Color.Black;
            _overlay.Font = new Font("Segoe UI", 12f);
            _overlay.Text = "File → Open Folder… (Ctrl+O)  •  Add Folder… (Ctrl+Shift+O)  •  or drop folders here to add them.\r\n\r\n" +
                            "Double-click / Enter: play   •   Space: pause   •   ←/→: seek   •   Del: Recycle Bin   •   F: fullscreen";
            _overlay.DoubleClick += (s, e) => ToggleFullscreen();

            _split.Dock = DockStyle.Fill;
            _split.FixedPanel = FixedPanel.Panel2;
            _split.BackColor = Color.FromArgb(50, 50, 50);
            _split.SplitterWidth = 4;
            _split.Panel1.BackColor = Color.Black;
            _split.Panel2.BackColor = BgPanel;
            _split.Panel1.Controls.Add(_video);
            _split.Panel1.Controls.Add(_overlay);
            _overlay.BringToFront();

            // ---------- playlist (right)
            BuildPlaylist();

            // ---------- controls (bottom)
            _controls.Dock = DockStyle.Bottom;
            _controls.Height = 56;
            _controls.BackColor = BgPanel;

            _seek.Dock = DockStyle.Top;
            _seek.BackColor = BgPanel;
            _seek.Enabled = false;
            _seek.Scrubbed += (s, e) => { if (_mp.IsSeekable) _mp.Position = (float)_seek.Value; UpdateTime(); };
            // hover thumbnail + time popup (replaces the plain time tooltip)
            _seek.HoverMoved += (v, x) =>
            {
                if (!_seek.Enabled || _mp.Length <= 0) { _preview.Hide(); return; }
                var anchor = _seek.PointToScreen(new Point(x, 0));
                _preview.Hover(v, Fmt((long)(v * _mp.Length)), anchor, Screen.FromControl(this).Bounds);
            };
            _seek.HoverEnded += (s, e) => _preview.Hide();

            var row = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill, WrapContents = false, BackColor = BgPanel,
                Padding = new Padding(4, 2, 0, 0),
            };
            row.Controls.Add(MakeButton("⏮", "Previous (P)", PlayPrev));
            row.Controls.Add(MakeButton("⏪", "Back 10 s (Shift+←)", () => SeekBy(-10000)));
            row.Controls.Add(_btnPlay = MakeButton("▶", "Play / Pause (Space)", TogglePause));
            row.Controls.Add(MakeButton("⏹", "Stop (S)", StopPlayback));
            row.Controls.Add(MakeButton("⏩", "Forward 10 s (Shift+→)", () => SeekBy(10000)));
            row.Controls.Add(MakeButton("⏭", "Next (N)", PlayNext));
            _time.AutoSize = false;
            _time.Size = new Size(140, 30);
            _time.TextAlign = ContentAlignment.MiddleLeft;
            _time.ForeColor = Fg;
            _time.Font = new Font("Consolas", 10f);
            _time.Margin = new Padding(10, 0, 0, 0);
            _time.Text = "--:-- / --:--";
            row.Controls.Add(_time);
            var del = MakeButton("🗑", "Delete selected → Recycle Bin (Del)\r\nShift+Del = delete permanently", () => DeleteSelected(false));
            del.ForeColor = Color.FromArgb(255, 110, 110);
            row.Controls.Add(del);

            var right = new FlowLayoutPanel
            {
                Dock = DockStyle.Right, Width = 190, WrapContents = false, BackColor = BgPanel,
                Padding = new Padding(0, 2, 8, 0),
            };
            right.Controls.Add(_btnMute = MakeButton("🔊", "Mute (M)", ToggleMute));
            _volume.Size = new Size(140, 30);
            _volume.BackColor = BgPanel;
            _volume.Value = _settings.Volume / 100.0;
            _volume.HoverText = v => $"{(int)Math.Round(v * 100)}%";
            _volume.Scrubbed += (s, e) => SetVolume((int)Math.Round(_volume.Value * 100));
            right.Controls.Add(_volume);

            _controls.Controls.Add(row);
            _controls.Controls.Add(right);
            _controls.Controls.Add(_seek);

            // ---------- status
            _status.BackColor = BgDark;
            _status.ForeColor = FgDim;
            _status.SizingGrip = true;
            _status.Renderer = new ToolStripProfessionalRenderer(new DarkColors());
            _statusState.Text = "Stopped";
            _statusState.Width = 80;
            _statusInfo.Spring = true;
            _statusInfo.TextAlign = ContentAlignment.MiddleLeft;
            _status.Items.Add(_statusState);
            _status.Items.Add(_statusInfo);

            // dock order: fill first, then edges (last added = outermost)
            Controls.Add(_split);
            Controls.Add(_controls);
            Controls.Add(_status);
            Controls.Add(_menu);
            MainMenuStrip = _menu;

            _timer.Tick += (s, e) => UpdateTime();
            _fsTimer.Tick += (s, e) => UpdateFullscreenControls();
            _timer.Start();

            DragEnter += (s, e) => e.Effect = e.Data.GetDataPresent(DataFormats.FileDrop) ? DragDropEffects.Link : DragDropEffects.None;
            DragDrop += (s, e) => OnDropped((string[])e.Data.GetData(DataFormats.FileDrop));

            SetVolume(_settings.Volume);

            Load += (s, e) =>
            {
                if (_settings.Maximized) WindowState = FormWindowState.Maximized;
                // Started minimized (e.g. a shortcut set to "Run: Minimized"): the split is only a few px wide
                // and SplitterDistance throws. Apply the saved playlist width once the window has real size.
                if (!ApplyPlaylistWidth())
                {
                    EventHandler retry = null;
                    retry = (s2, e2) => { if (ApplyPlaylistWidth()) _split.SizeChanged -= retry; };
                    _split.SizeChanged += retry;
                }
                var saved = _settings.Folders.ToList();
                if (startFolder != null && File.Exists(startFolder))
                {
                    // opened with a file: keep the saved folder set if it already covers that file
                    var dir = Path.GetDirectoryName(startFolder);
                    _ = LoadFolders(saved.Any(f => Covers(f, dir)) ? saved : new List<string> { dir }, startFolder);
                }
                else if (startFolder != null && Directory.Exists(startFolder))
                    _ = LoadFolders(new[] { startFolder });
                else if (saved.Count > 0)
                    _ = LoadFolders(saved);
            };
        }

        bool _splitApplied;

        /// <summary>Sets the playlist width from settings; false (nothing done) while the split is too small.</summary>
        bool ApplyPlaylistWidth()
        {
            if (_splitApplied) return true;
            int max = _split.Width - _split.Panel2MinSize - _split.SplitterWidth;
            if (WindowState == FormWindowState.Minimized || max < 200) return false;
            _split.SplitterDistance = Math.Min(max, Math.Max(200, _split.Width - _settings.PlaylistWidth - _split.SplitterWidth));
            _splitApplied = true;
            return true;
        }

        // =====================================================================
        // UI building
        // =====================================================================

        void BuildMenu()
        {
            _menu.BackColor = BgPanel;
            _menu.ForeColor = Fg;
            _menu.Renderer = new ToolStripProfessionalRenderer(new DarkColors());

            var file = new ToolStripMenuItem("&File");
            file.DropDownItems.Add(new ToolStripMenuItem("&Open Folder…", null, (s, e) => BrowseFolder(false)) { ShortcutKeys = Keys.Control | Keys.O, ToolTipText = "Replace the folder list with one folder" });
            file.DropDownItems.Add(new ToolStripMenuItem("&Add Folder…", null, (s, e) => BrowseFolder(true)) { ShortcutKeys = Keys.Control | Keys.Shift | Keys.O, ToolTipText = "Add a folder: its videos are listed together with the others" });
            var remove = new ToolStripMenuItem("Re&move Folder");
            remove.DropDownItems.Add("(none)"); // placeholder so the arrow shows; rebuilt on opening
            remove.DropDownOpening += (s, e) =>
            {
                remove.DropDownItems.Clear();
                foreach (var f in _folders.ToList())
                    remove.DropDownItems.Add(new ToolStripMenuItem(f, null, (s2, e2) => RemoveFolder(f)) { ForeColor = Fg });
                if (_folders.Count > 1)
                {
                    remove.DropDownItems.Add(new ToolStripSeparator());
                    remove.DropDownItems.Add(new ToolStripMenuItem("Remove all", null, (s2, e2) => _ = LoadFolders(new string[0])) { ForeColor = Fg });
                }
                if (_folders.Count == 0) remove.DropDownItems.Add(new ToolStripMenuItem("(no folders)") { Enabled = false });
            };
            file.DropDownItems.Add(remove);
            file.DropDownItems.Add(new ToolStripMenuItem("&Refresh", null, (s, e) => Refresh_()) { ShortcutKeys = Keys.F5 });
            file.DropDownItems.Add(new ToolStripMenuItem("Show folder in &Explorer", null, (s, e) =>
            {
                // the selected video's folder (there may be several folders), else the first one
                var sel = SelectedItems().FirstOrDefault();
                var dir = sel != null ? Path.GetDirectoryName(sel.Path) : _folders.FirstOrDefault();
                if (dir != null) Process.Start("explorer.exe", Quote(dir));
            }));
            file.DropDownItems.Add(new ToolStripSeparator());
            file.DropDownItems.Add(new ToolStripMenuItem("E&xit", null, (s, e) => Close()));

            var play = new ToolStripMenuItem("&Play");
            play.DropDownItems.Add(new ToolStripMenuItem("Play selected\tEnter", null, (s, e) => PlaySelected()));
            play.DropDownItems.Add(new ToolStripMenuItem("Play / Pause\tSpace", null, (s, e) => TogglePause()));
            play.DropDownItems.Add(new ToolStripMenuItem("Stop\tS", null, (s, e) => StopPlayback()));
            play.DropDownItems.Add(new ToolStripMenuItem("Next\tN", null, (s, e) => PlayNext()));
            play.DropDownItems.Add(new ToolStripMenuItem("Previous\tP", null, (s, e) => PlayPrev()));
            play.DropDownItems.Add(new ToolStripSeparator());
            play.DropDownItems.Add(new ToolStripMenuItem("Fullscreen\tF / double-click", null, (s, e) => ToggleFullscreen()));
            play.DropDownItems.Add(new ToolStripMenuItem("Mute\tM", null, (s, e) => ToggleMute()));

            var edit = new ToolStripMenuItem("&Edit");
            edit.DropDownItems.Add(new ToolStripMenuItem("Delete → Recycle Bin\tDel", null, (s, e) => DeleteSelected(false)));
            edit.DropDownItems.Add(new ToolStripMenuItem("Delete permanently\tShift+Del", null, (s, e) => DeleteSelected(true)));
            edit.DropDownItems.Add(new ToolStripSeparator());
            edit.DropDownItems.Add(new ToolStripMenuItem("Find / filter", null, (s, e) => { _filter.Focus(); _filter.SelectAll(); }) { ShortcutKeys = Keys.Control | Keys.F });

            var opts = new ToolStripMenuItem("&Options");
            _miRecursive = new ToolStripMenuItem("Include &subfolders", null, (s, e) =>
            {
                _settings.Recursive = _miRecursive.Checked = !_miRecursive.Checked;
                Refresh_();
            }) { Checked = _settings.Recursive };
            _miConfirm = new ToolStripMenuItem("&Confirm before moving to Recycle Bin", null, (s, e) =>
                _settings.ConfirmRecycle = _miConfirm.Checked = !_miConfirm.Checked) { Checked = _settings.ConfirmRecycle };
            _miAutoNext = new ToolStripMenuItem("&Auto-play next video", null, (s, e) =>
                _settings.AutoNext = _miAutoNext.Checked = !_miAutoNext.Checked) { Checked = _settings.AutoNext };
            opts.DropDownItems.Add(_miRecursive);
            opts.DropDownItems.Add(_miConfirm);
            opts.DropDownItems.Add(_miAutoNext);

            // Sort: one key (checked) + direction (checked); checks refreshed each time the menu opens
            var sort = new ToolStripMenuItem("&Sort");
            var keys = new[]
            {
                new ToolStripMenuItem("By &name", null, (s, e) => SetSort(SortKey.Name, null)) { Tag = SortKey.Name },
                new ToolStripMenuItem("By date &modified", null, (s, e) => SetSort(SortKey.Modified, null)) { Tag = SortKey.Modified, ToolTipText = "Last time the file was changed (kept when a file is copied)" },
                new ToolStripMenuItem("By date &added", null, (s, e) => SetSort(SortKey.Created, null)) { Tag = SortKey.Created, ToolTipText = "When the file was created on this disk (download / copy time)" },
                new ToolStripMenuItem("By si&ze", null, (s, e) => SetSort(SortKey.Size, null)) { Tag = SortKey.Size },
            };
            var asc = new ToolStripMenuItem("A&scending", null, (s, e) => SetSort(null, false));
            var desc = new ToolStripMenuItem("&Descending", null, (s, e) => SetSort(null, true));
            sort.DropDownItems.AddRange(keys);
            sort.DropDownItems.Add(new ToolStripSeparator());
            sort.DropDownItems.Add(asc);
            sort.DropDownItems.Add(desc);
            sort.DropDownOpening += (s, e) =>
            {
                foreach (var k in keys) k.Checked = (SortKey)k.Tag == _settings.SortBy;
                bool byName = _settings.SortBy == SortKey.Name, bySize = _settings.SortBy == SortKey.Size;
                asc.Text = byName ? "A&scending (A → Z)" : bySize ? "A&scending (smallest first)" : "A&scending (oldest first)";
                desc.Text = byName ? "&Descending (Z → A)" : bySize ? "&Descending (biggest first)" : "&Descending (newest first)";
                asc.Checked = !_settings.SortDesc;
                desc.Checked = _settings.SortDesc;
            };

            var help = new ToolStripMenuItem("&Help");
            help.DropDownItems.Add(new ToolStripMenuItem("Keyboard shortcuts", null, (s, e) => MessageBox.Show(this,
                "Enter / double-click\tPlay selected\r\n" +
                "Space\t\tPlay / pause\r\n" +
                "S\t\tStop\r\n" +
                "N / P\t\tNext / previous video\r\n" +
                "← / →\t\tSeek 5 s\r\n" +
                "Shift+← / →\tSeek 30 s\r\n" +
                "Ctrl+↑ / ↓\tVolume\r\n" +
                "M\t\tMute\r\n" +
                "F, F11, Alt+Enter\tFullscreen (Esc to leave)\r\n" +
                "Del\t\tMove selected to Recycle Bin\r\n" +
                "Shift+Del\tDelete selected permanently\r\n" +
                "Ctrl+F\t\tFilter the playlist\r\n" +
                "Ctrl+O\t\tOpen folder\r\n" +
                "Ctrl+Shift+O\tAdd folder\r\n" +
                "F5\t\tRefresh",
                "Keyboard shortcuts", MessageBoxButtons.OK, MessageBoxIcon.Information)));

            _menu.Items.AddRange(new ToolStripItem[] { file, play, edit, sort, opts, help });
            foreach (ToolStripMenuItem top in _menu.Items) ColorMenu(top);
        }

        static void ColorMenu(ToolStripMenuItem item)
        {
            item.ForeColor = Fg;
            foreach (ToolStripItem child in item.DropDownItems)
            {
                child.ForeColor = Fg;
                if (child is ToolStripMenuItem mi) ColorMenu(mi);
            }
        }

        void BuildPlaylist()
        {
            var top = new Panel { Dock = DockStyle.Top, Height = 58, BackColor = BgPanel, Padding = new Padding(6, 4, 6, 4) };
            _folderLabel.Dock = DockStyle.Top;
            _folderLabel.Height = 20;
            _folderLabel.ForeColor = FgDim;
            _folderLabel.AutoEllipsis = true;
            _folderLabel.Text = "(no folder)";
            _filter.Dock = DockStyle.Top;
            _filter.BackColor = BgInput;
            _filter.ForeColor = Fg;
            _filter.BorderStyle = BorderStyle.FixedSingle;
            SetCue(_filter, "Filter… (Ctrl+F)");

            // ✕ inside the right edge of the box: shown only while there is text, click = clear the filter
            var clear = new Label
            {
                Text = "✕",
                Dock = DockStyle.Right,
                Width = 20,
                TextAlign = ContentAlignment.MiddleCenter,
                ForeColor = FgDim,
                BackColor = BgInput,
                Cursor = Cursors.Hand,
                Visible = false,
            };
            new ToolTip().SetToolTip(clear, "Clear filter (Esc)");
            clear.MouseEnter += (s, e) => clear.ForeColor = Fg;
            clear.MouseLeave += (s, e) => clear.ForeColor = FgDim;
            clear.MouseUp += (s, e) => { if (e.Button == MouseButtons.Left && clear.ClientRectangle.Contains(e.Location)) ClearFilter(); };
            _filter.Controls.Add(clear);
            // keep typed text from running under the ✕
            _filter.HandleCreated += (s, e) =>
                SendMessage(_filter.Handle, 0xD3 /*EM_SETMARGINS*/, (IntPtr)2 /*EC_RIGHTMARGIN*/, (IntPtr)(clear.Width << 16));
            _filter.TextChanged += (s, e) => { clear.Visible = _filter.TextLength > 0; ApplyFilter(); };
            top.Controls.Add(_filter);
            top.Controls.Add(_folderLabel);

            _countLabel.Dock = DockStyle.Bottom;
            _countLabel.Height = 20;
            _countLabel.ForeColor = FgDim;
            _countLabel.Padding = new Padding(6, 2, 0, 0);

            _list.Dock = DockStyle.Fill;
            _list.View = View.Details;
            _list.HeaderStyle = ColumnHeaderStyle.None;
            _list.FullRowSelect = true;
            _list.HideSelection = false;
            _list.MultiSelect = true;
            _list.BorderStyle = BorderStyle.None;
            _list.BackColor = BgPanel;
            _list.ForeColor = Fg;
            _list.VirtualMode = true;
            _list.ShowItemToolTips = true;
            _list.Columns.Add("#", 50);
            _list.Columns.Add("Name", 300);
            _list.Columns.Add("Size", 70, HorizontalAlignment.Right);
            _list.RetrieveVirtualItem += OnRetrieveItem;
            _list.DoubleClick += (s, e) => PlaySelected();
            _list.Resize += (s, e) => FitColumns();
            _list.HandleCreated += (s, e) => SetWindowTheme(_list.Handle, "DarkMode_Explorer", null);

            var ctx = new ContextMenuStrip { Renderer = new ToolStripProfessionalRenderer(new DarkColors()), BackColor = BgPanel, ForeColor = Fg };
            ctx.Items.Add("Play", null, (s, e) => PlaySelected());
            ctx.Items.Add("Show in Explorer", null, (s, e) => ShowInExplorer());
            ctx.Items.Add("Copy path", null, (s, e) => CopyPaths());
            ctx.Items.Add(new ToolStripSeparator());
            ctx.Items.Add("Delete → Recycle Bin   (Del)", null, (s, e) => DeleteSelected(false));
            ctx.Items.Add("Delete permanently   (Shift+Del)", null, (s, e) => DeleteSelected(true));
            foreach (ToolStripItem i in ctx.Items) i.ForeColor = Fg;
            _list.ContextMenuStrip = ctx;

            _split.Panel2.Controls.Add(_list);
            _split.Panel2.Controls.Add(_countLabel);
            _split.Panel2.Controls.Add(top);
        }

        Button MakeButton(string glyph, string tip, Action click)
        {
            var b = new Button
            {
                Text = glyph,
                Size = new Size(38, 30),
                FlatStyle = FlatStyle.Flat,
                ForeColor = Fg,
                BackColor = BgPanel,
                Font = new Font("Segoe UI Symbol", 12f),
                Margin = new Padding(1, 0, 1, 0),
                TabStop = false,
                UseVisualStyleBackColor = false,
            };
            b.FlatAppearance.BorderSize = 0;
            b.FlatAppearance.MouseOverBackColor = Color.FromArgb(60, 60, 60);
            b.FlatAppearance.MouseDownBackColor = Color.FromArgb(80, 80, 80);
            b.Click += (s, e) => { click(); _list.Focus(); };
            new ToolTip().SetToolTip(b, tip);
            return b;
        }

        void FitColumns()
        {
            if (_list.Columns.Count < 3) return;
            int digits = Math.Max(3, _view.Count.ToString().Length);
            _list.Columns[0].Width = TextRenderer.MeasureText(new string('0', digits + 2), _list.Font).Width + 6;
            bool byDate = _settings.SortBy == SortKey.Modified || _settings.SortBy == SortKey.Created;
            _list.Columns[2].Width = byDate ? TextRenderer.MeasureText("0000-00-00", _list.Font).Width + 12 : 72;
            _list.Columns[1].Width = Math.Max(80, _list.ClientSize.Width - _list.Columns[0].Width - _list.Columns[2].Width - 2);
        }

        // =====================================================================
        // Folder scanning
        // =====================================================================

        void BrowseFolder(bool add)
        {
            using (var dlg = new FolderBrowserDialog
            {
                Description = add ? "Add a folder: its videos are listed together with the others" : "Choose a folder with videos",
                SelectedPath = _folders.LastOrDefault() ?? "",
            })
                if (dlg.ShowDialog(this) == DialogResult.OK)
                    _ = add ? AddFolders(new[] { dlg.SelectedPath }) : LoadFolders(new[] { dlg.SelectedPath });
        }

        void Refresh_()
        {
            if (_folders.Count > 0) _ = LoadFolders(_folders.ToList(), _playing?.Path);
        }

        // Dropping adds to the list (folders as they are, a file by its folder) and selects a dropped file.
        void OnDropped(string[] paths)
        {
            if (paths == null || paths.Length == 0) return;
            var dirs = new List<string>();
            string selectFile = null;
            foreach (var p in paths)
            {
                if (Directory.Exists(p)) dirs.Add(p);
                else if (File.Exists(p)) { dirs.Add(Path.GetDirectoryName(p)); selectFile = selectFile ?? p; }
            }
            if (dirs.Count > 0) _ = AddFolders(dirs, selectFile);
        }

        Task AddFolders(IEnumerable<string> dirs, string selectPath = null)
        {
            var list = _folders.ToList();
            foreach (var d in dirs)
                if (!list.Any(f => Covers(f, d))) list.Add(d); // already covered (same folder) = nothing to add
            return LoadFolders(list, selectPath ?? _playing?.Path);
        }

        void RemoveFolder(string folder)
        {
            _ = LoadFolders(_folders.Where(f => !PathEq(f, folder)).ToList(), _playing?.Path);
        }

        /// <summary>True when <paramref name="folder"/> is the same folder as <paramref name="dir"/>
        /// (or, with subfolders on, a parent of it).</summary>
        bool Covers(string folder, string dir)
        {
            string a = folder.TrimEnd('\\', '/') + "\\", b = dir.TrimEnd('\\', '/') + "\\";
            return PathEq(a, b) || (_settings.Recursive && b.StartsWith(a, StringComparison.OrdinalIgnoreCase));
        }

        string FoldersTitle() =>
            _folders.Count == 0 ? "(no folder)" : _folders.Count == 1 ? _folders[0] : _folders.Count + " folders";

        async Task LoadFolders(IEnumerable<string> folders, string selectPath = null)
        {
            int token = ++_scanToken;
            var list = new List<string>();
            foreach (var f in folders)
                if (!string.IsNullOrWhiteSpace(f) && !list.Any(x => PathEq(x.TrimEnd('\\'), f.TrimEnd('\\')))) list.Add(f);
            _folders.Clear();
            _folders.AddRange(list);
            _settings.Folders = list.ToList();

            _folderLabel.Text = list.Count <= 1 ? FoldersTitle() : list.Count + " folders:  " + string.Join("  •  ", list);
            new ToolTip().SetToolTip(_folderLabel, list.Count == 0 ? "" : string.Join("\r\n", list));
            _countLabel.Text = "Scanning…";
            bool recursive = _settings.Recursive;
            var sortBy = _settings.SortBy;
            bool sortDesc = _settings.SortDesc;

            var items = await Task.Run(() =>
            {
                // missing folders (unplugged drive…) are skipped but stay in the list for next time
                var all = new List<VideoItem>();
                var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase); // overlapping folders: list a file once
                foreach (var f in list)
                    if (Directory.Exists(f))
                        foreach (var it in Scan(f, recursive))
                            if (seen.Add(it.Path)) all.Add(it);
                SortItems(all, sortBy, sortDesc); // all folders mixed together
                return all;
            });
            if (token != _scanToken) return; // a newer scan started

            _all.Clear();
            _all.AddRange(items);
            // keep the "now playing" marker pointing at the new object for the same file
            if (_playing != null)
                _playing = _all.FirstOrDefault(i => PathEq(i.Path, _playing.Path)) ?? _playing;
            ApplyFilter();

            var sel = selectPath ?? _playing?.Path;
            int idx = sel == null ? -1 : _view.FindIndex(i => PathEq(i.Path, sel));
            SelectIndex(idx >= 0 ? idx : 0);
            if (!_filter.Focused) _list.Focus();
            if (_playing == null) Text = "Video Browser — " + FoldersTitle();
        }

        static List<VideoItem> Scan(string root, bool recursive)
        {
            var result = new List<VideoItem>();
            var stack = new Stack<string>();
            stack.Push(root);
            while (stack.Count > 0)
            {
                var dir = stack.Pop();
                try
                {
                    foreach (var f in Directory.EnumerateFiles(dir))
                    {
                        if (!VideoExt.Contains(Path.GetExtension(f))) continue;
                        var item = new VideoItem { Path = f, Display = f.Substring(root.Length).TrimStart('\\', '/') };
                        try
                        {
                            var fi = new FileInfo(f);
                            item.Size = fi.Length;
                            item.Modified = fi.LastWriteTime;
                            item.Created = fi.CreationTime;
                        }
                        catch { }
                        result.Add(item);
                    }
                    if (recursive)
                        foreach (var d in Directory.EnumerateDirectories(dir))
                        {
                            var attr = File.GetAttributes(d);
                            if ((attr & (FileAttributes.Hidden | FileAttributes.System)) == 0) stack.Push(d);
                        }
                }
                catch { /* access denied etc. — skip this folder */ }
            }
            return result; // sorted by the caller (SortItems)
        }

        static void SortItems(List<VideoItem> items, SortKey by, bool desc)
        {
            // ties (same date / size) fall back to the name, always A→Z, so the order is stable and readable
            Comparison<VideoItem> name = (a, b) => StrCmpLogicalW(a.Display, b.Display);
            Comparison<VideoItem> key;
            switch (by)
            {
                case SortKey.Modified: key = (a, b) => a.Modified.CompareTo(b.Modified); break;
                case SortKey.Created: key = (a, b) => a.Created.CompareTo(b.Created); break;
                case SortKey.Size: key = (a, b) => a.Size.CompareTo(b.Size); break;
                default: key = name; break;
            }
            items.Sort((a, b) =>
            {
                int c = desc ? key(b, a) : key(a, b);
                return c != 0 || by == SortKey.Name ? c : name(a, b);
            });
        }

        /// <summary>Sort menu: re-sort what is loaded (no rescan), keeping the selection in view.</summary>
        void SetSort(SortKey? by, bool? desc)
        {
            if (by.HasValue)
            {
                // a new key starts in the natural direction: names A→Z, dates and sizes newest/biggest first
                if (by.Value != _settings.SortBy && !desc.HasValue) _settings.SortDesc = by.Value != SortKey.Name;
                _settings.SortBy = by.Value;
            }
            if (desc.HasValue) _settings.SortDesc = desc.Value;
            var keep = SelectedItems().FirstOrDefault() ?? _playing;
            SortItems(_all, _settings.SortBy, _settings.SortDesc);
            ApplyFilter();
            if (keep != null) SelectIndex(_view.IndexOf(keep));
        }

        void ApplyFilter()
        {
            var q = _filter.Text.Trim();
            var terms = q.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            _view = terms.Length == 0
                ? new List<VideoItem>(_all)
                : _all.Where(i => terms.All(t => i.Display.IndexOf(t, StringComparison.OrdinalIgnoreCase) >= 0)).ToList();

            _list.SelectedIndices.Clear();
            _list.VirtualListSize = _view.Count;
            _list.Invalidate();
            FitColumns();
            _list.Invalidate();
            UpdateCount();
        }

        // ✕ button: show the whole list again, with the playing video selected and in view
        void ClearFilter()
        {
            _filter.Clear();
            if (_playing != null) SelectIndex(_view.IndexOf(_playing));
            _list.Focus();
        }

        void UpdateCount()
        {
            long total = _view.Sum(i => i.Size);
            _countLabel.Text = _view.Count == _all.Count
                ? $"{_all.Count} videos  •  {FmtSize(total)}"
                : $"{_view.Count} of {_all.Count} videos  •  {FmtSize(total)}";
        }

        void OnRetrieveItem(object sender, RetrieveVirtualItemEventArgs e)
        {
            // WinForms may ask for a stale index while VirtualListSize is shrinking
            if (e.ItemIndex < 0 || e.ItemIndex >= _view.Count)
            {
                var blank = new ListViewItem("");
                blank.SubItems.Add("");
                blank.SubItems.Add("");
                e.Item = blank;
                return;
            }
            var v = _view[e.ItemIndex];
            int digits = Math.Max(3, _view.Count.ToString().Length);
            var it = new ListViewItem("[" + (e.ItemIndex + 1).ToString().PadLeft(digits, '0') + "]")
            {
                ToolTipText = v.Path + "\r\n" + FmtSize(v.Size) +
                              "   •   modified " + FmtDate(v.Modified) + "   •   added " + FmtDate(v.Created),
                ForeColor = FgDim,
                UseItemStyleForSubItems = false,
            };
            var name = it.SubItems.Add(v.Display);
            // right column = the value being sorted on, when it's a date; else the size
            var size = it.SubItems.Add(_settings.SortBy == SortKey.Modified ? FmtDate(v.Modified)
                                     : _settings.SortBy == SortKey.Created ? FmtDate(v.Created)
                                     : FmtSize(v.Size));
            size.ForeColor = FgDim;
            if (v == _playing)
            {
                it.ForeColor = Accent;
                name.ForeColor = Accent;
                name.Font = new Font(_list.Font, FontStyle.Bold);
            }
            else name.ForeColor = Fg;
            e.Item = it;
        }

        void SelectIndex(int idx)
        {
            _list.SelectedIndices.Clear();
            if (idx < 0 || idx >= _view.Count) return;
            _list.SelectedIndices.Add(idx);
            _list.FocusedItem = _list.Items[idx];
            _list.EnsureVisible(idx);
        }

        List<VideoItem> SelectedItems() =>
            _list.SelectedIndices.Cast<int>().OrderBy(i => i).Where(i => i < _view.Count).Select(i => _view[i]).ToList();

        // =====================================================================
        // Playback
        // =====================================================================

        void PlaySelected()
        {
            var sel = SelectedItems();
            if (sel.Count > 0) Play(sel[0]);
        }

        void Play(VideoItem item)
        {
            if (item == null) return;
            if (!File.Exists(item.Path))
            {
                SetStatus("File no longer exists: " + item.Path);
                return;
            }
            _playing = item;
            using (var media = new Media(_libVLC, item.Path, FromType.FromPath))
                _mp.Play(media);
            _preview.Open(item.Path);
            _overlay.Visible = false;
            _seek.Enabled = true;
            Text = "Video Browser — " + Path.GetFileName(item.Path);
            _statusInfo.Text = $"{FmtSize(item.Size)}   {item.Path}";
            _list.Invalidate();
            int idx = _view.IndexOf(item);
            if (idx >= 0) { SelectIndex(idx); }
        }

        void TogglePause()
        {
            if (_playing == null) { PlaySelected(); return; }
            var st = _mp.State;
            if (st == VLCState.Stopped || st == VLCState.Ended || st == VLCState.NothingSpecial || st == VLCState.Error)
                Play(_playing);
            else
                _mp.Pause();
        }

        void StopPlayback()
        {
            _mp.Stop();
            _preview.Close();
            _seek.Value = 0;
            _seek.Enabled = false;
            UpdateTime();
        }

        void PlayNext()
        {
            if (_view.Count == 0) return;
            int idx = _playing == null ? -1 : _view.IndexOf(_playing);
            if (idx < 0) { var s = SelectedItems(); idx = s.Count > 0 ? _view.IndexOf(s[0]) - 1 : -1; }
            if (idx + 1 < _view.Count) Play(_view[idx + 1]);
        }

        void PlayPrev()
        {
            if (_view.Count == 0) return;
            int idx = _playing == null ? _view.Count : _view.IndexOf(_playing);
            if (idx < 0) idx = _view.Count;
            if (_mp.Time > 3000 && _playing != null && idx < _view.Count) { _mp.Time = 0; return; } // restart current first
            if (idx - 1 >= 0) Play(_view[idx - 1]);
        }

        void OnEndReached()
        {
            // don't change playback/selection under an open dialog (e.g. delete confirmation)
            if (_inDialog) { _endPending = true; return; }
            if (_settings.AutoNext && _playing != null)
            {
                int idx = _view.IndexOf(_playing);
                if (idx >= 0 && idx + 1 < _view.Count) { Play(_view[idx + 1]); return; }
            }
            _mp.Stop();
        }

        void SeekBy(long ms)
        {
            if (!_mp.IsSeekable || _mp.Length <= 0) return;
            _mp.Time = Math.Max(0, Math.Min(_mp.Length - 500, _mp.Time + ms));
            UpdateTime();
        }

        void SetVolume(int v)
        {
            v = Math.Max(0, Math.Min(100, v));
            _settings.Volume = v;
            if (!_volume.Dragging) _volume.Value = v / 100.0;
            if (v > 0) _muted = false;   // moving the volume up un-mutes, like most players
            ApplyAudio();
        }

        void ToggleMute()
        {
            _muted = !_muted;
            ApplyAudio();
        }

        // Mute is tracked here, not read back from libvlc: libvlc 3 only applies mute/volume to an
        // existing audio output (nothing while stopped), applies it asynchronously (reading
        // _mp.Mute right after setting it returns the old value), and a new file starts unmuted.
        // So the state lives in _muted and is pushed again every time a file starts playing.
        void ApplyAudio()
        {
            _mp.Volume = _muted ? 0 : _settings.Volume;
            _mp.Mute = _muted;
            UpdateMuteGlyph();
        }

        void UpdateMuteGlyph()
        {
            _btnMute.Text = _muted || _settings.Volume == 0 ? "🔇" : "🔊";
        }

        void UpdateTime()
        {
            long len = _mp.Length, t = _mp.Time;
            var st = _mp.State;
            bool active = st == VLCState.Playing || st == VLCState.Paused || st == VLCState.Buffering || st == VLCState.Opening;
            if (active && len > 0)
            {
                _time.Text = Fmt(t) + " / " + Fmt(len);
                if (!_seek.Dragging) _seek.Value = t / (double)len;
            }
            else if (!active)
            {
                _time.Text = "--:-- / --:--";
            }
            _btnPlay.Text = st == VLCState.Playing ? "⏸" : "▶";
            _statusState.Text = st == VLCState.NothingSpecial ? "Ready" : st.ToString();
        }

        void SetStatus(string text) => _statusInfo.Text = text;

        // =====================================================================
        // Delete
        // =====================================================================

        void DeleteSelected(bool permanent)
        {
            var items = SelectedItems();
            if (items.Count == 0) return;

            bool endPending = false;
            if (permanent || _settings.ConfirmRecycle)
            {
                var what = items.Count == 1
                    ? "\"" + Path.GetFileName(items[0].Path) + "\"  (" + FmtSize(items[0].Size) + ")"
                    : items.Count + " files  (" + FmtSize(items.Sum(i => i.Size)) + ")";
                var msg = permanent
                    ? "PERMANENTLY delete " + what + "?\r\n\r\nThis cannot be undone."
                    : "Move " + what + " to the Recycle Bin?";
                DialogResult r;
                _inDialog = true;
                try
                {
                    r = MessageBox.Show(this, msg, permanent ? "Delete permanently" : "Move to Recycle Bin",
                        MessageBoxButtons.YesNo, permanent ? MessageBoxIcon.Warning : MessageBoxIcon.Question,
                        permanent ? MessageBoxDefaultButton.Button2 : MessageBoxDefaultButton.Button1);
                }
                finally { _inDialog = false; }
                if (r != DialogResult.Yes)
                {
                    if (_endPending) { _endPending = false; OnEndReached(); }
                    return;
                }
                endPending = _endPending;
                _endPending = false;
            }

            int firstIdx = _view.IndexOf(items[0]);
            bool deletingPlaying = _playing != null && items.Contains(_playing);
            bool wasRunning = deletingPlaying && (_mp.State == VLCState.Playing || _mp.State == VLCState.Paused ||
                                                  _mp.State == VLCState.Buffering || (endPending && _settings.AutoNext));
            if (deletingPlaying)
            {
                _mp.Stop();          // releases the file handle
                _preview.Close();    // ...and so does the thumbnail player
                _playing = null;
                _overlay.Visible = true;
                _seek.Value = 0;
                _seek.Enabled = false;
                Text = "Video Browser — " + FoldersTitle();
            }

            int ok = 0;
            var errors = new StringBuilder();
            Cursor = Cursors.WaitCursor;
            try
            {
                foreach (var item in items)
                {
                    try
                    {
                        WaitUntilUnlocked(item.Path);
                        if (permanent)
                            File.Delete(item.Path);
                        else
                            FileSystem.DeleteFile(item.Path, UIOption.OnlyErrorDialogs, RecycleOption.SendToRecycleBin);
                        _all.Remove(item);
                        ok++;
                    }
                    catch (OperationCanceledException) { }
                    catch (Exception ex)
                    {
                        if (!File.Exists(item.Path)) { _all.Remove(item); continue; }
                        errors.AppendLine(Path.GetFileName(item.Path) + ": " + ex.Message);
                    }
                }
            }
            finally { Cursor = Cursors.Default; }

            ApplyFilter();
            int next = Math.Min(firstIdx, _view.Count - 1);
            SelectIndex(next);
            SetStatus($"{(permanent ? "Deleted" : "Moved to Recycle Bin")}: {ok} file(s)");

            if (errors.Length > 0)
                MessageBox.Show(this, errors.ToString(), "Some files could not be deleted", MessageBoxButtons.OK, MessageBoxIcon.Error);

            // keep the flow going: if we just deleted what was playing, play the next one
            if (wasRunning && next >= 0) Play(_view[next]);
            else if (endPending && !deletingPlaying) OnEndReached();
        }

        static void WaitUntilUnlocked(string path)
        {
            for (int i = 0; i < 20; i++)
            {
                try
                {
                    using (new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.None)) return;
                }
                catch (FileNotFoundException) { return; }
                catch (IOException) { Thread.Sleep(100); }
                catch { return; }
            }
        }

        // =====================================================================
        // Misc actions
        // =====================================================================

        void ShowInExplorer()
        {
            var sel = SelectedItems();
            if (sel.Count > 0) Process.Start("explorer.exe", "/select," + Quote(sel[0].Path));
        }

        void CopyPaths()
        {
            var sel = SelectedItems();
            if (sel.Count > 0) Clipboard.SetText(string.Join(Environment.NewLine, sel.Select(i => i.Path)));
        }

        void ToggleFullscreen()
        {
            _fullscreen = !_fullscreen;
            SuspendLayout();
            if (_fullscreen)
            {
                _prevState = WindowState;
                _prevBounds = WindowState == FormWindowState.Normal ? Bounds : RestoreBounds;
                _menu.Visible = false;
                _status.Visible = false;
                _split.Panel2Collapsed = true;
                FormBorderStyle = FormBorderStyle.None;
                WindowState = FormWindowState.Normal;
                Bounds = Screen.FromControl(this).Bounds;
                // controls float over the bottom of the video instead of taking space;
                // hidden, and shown only while the mouse is over their area (UpdateFullscreenControls)
                _controls.Dock = DockStyle.None;
                _controls.Bounds = new Rectangle(0, ClientSize.Height - _controls.Height, ClientSize.Width, _controls.Height);
                _controls.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
                _controls.BringToFront();
                _controls.Visible = false;
                _fsTimer.Start();
            }
            else
            {
                _fsTimer.Stop();
                FormBorderStyle = FormBorderStyle.Sizable;
                _menu.Visible = true;
                _controls.Anchor = AnchorStyles.Top | AnchorStyles.Left;
                _controls.Dock = DockStyle.Bottom;
                _split.BringToFront(); // restore dock order: fill must stay in front of the bottom panel
                _controls.Visible = true;
                _status.Visible = true;
                _split.Panel2Collapsed = false;
                Bounds = _prevBounds;
                WindowState = _prevState;
            }
            ResumeLayout();
            _list.Focus();
        }

        // Polled from _fsTimer (fullscreen only): the VLC video surface is a native child window, so relying on
        // MouseMove events from it is unreliable — the cursor position works regardless.
        void UpdateFullscreenControls()
        {
            if (!_fullscreen) return;
            // like MPC: visible only while the cursor is over the bar's area (or a slider is being dragged)
            bool over = RectangleToScreen(_controls.Bounds).Contains(Cursor.Position);
            bool show = over || _seek.Dragging || _volume.Dragging;
            if (_controls.Visible != show) _controls.Visible = show;
            if (!show) _preview.Hide();
        }

        // =====================================================================
        // Keyboard
        // =====================================================================

        protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
        {
            if (_filter.Focused)
            {
                if (keyData == Keys.Escape) { if (_filter.Text.Length > 0) _filter.Clear(); else _list.Focus(); return true; }
                if (keyData == Keys.Enter || keyData == Keys.Down) { _list.Focus(); if (_list.SelectedIndices.Count == 0) SelectIndex(0); return true; }
                return base.ProcessCmdKey(ref msg, keyData);
            }

            switch (keyData)
            {
                case Keys.Space: TogglePause(); return true;
                case Keys.Enter: PlaySelected(); return true;
                case Keys.Left: SeekBy(-5000); return true;
                case Keys.Right: SeekBy(5000); return true;
                case Keys.Shift | Keys.Left: SeekBy(-30000); return true;
                case Keys.Shift | Keys.Right: SeekBy(30000); return true;
                case Keys.Control | Keys.Up: SetVolume(_settings.Volume + 5); return true;
                case Keys.Control | Keys.Down: SetVolume(_settings.Volume - 5); return true;
                case Keys.Delete: DeleteSelected(false); return true;
                case Keys.Shift | Keys.Delete: DeleteSelected(true); return true;
                case Keys.N: case Keys.MediaNextTrack: PlayNext(); return true;
                case Keys.P: case Keys.MediaPreviousTrack: PlayPrev(); return true;
                case Keys.MediaPlayPause: TogglePause(); return true;
                case Keys.S: case Keys.MediaStop: StopPlayback(); return true;
                case Keys.M: ToggleMute(); return true;
                case Keys.F: case Keys.F11: case Keys.Alt | Keys.Enter: ToggleFullscreen(); return true;
                case Keys.Escape: if (_fullscreen) { ToggleFullscreen(); return true; } break;
            }
            return base.ProcessCmdKey(ref msg, keyData);
        }

        // =====================================================================
        // Lifecycle
        // =====================================================================

        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            int on = 1;
            DwmSetWindowAttribute(Handle, 20, ref on, sizeof(int)); // dark title bar
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (_fullscreen) ToggleFullscreen();
            _settings.Maximized = WindowState == FormWindowState.Maximized;
            _settings.WindowBounds = WindowState == FormWindowState.Normal ? Bounds : RestoreBounds;
            if (_splitApplied) _settings.PlaylistWidth = _split.Panel2.Width; // never restored = keep the saved width
            _settings.Save();
            _timer.Stop();
            _preview.Dispose();
            _mp.Stop();
            base.OnFormClosing(e);
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            _video.MediaPlayer = null;
            _mp.Dispose();
            _libVLC.Dispose();
            base.OnFormClosed(e);
        }

        // =====================================================================
        // Helpers
        // =====================================================================

        static string Fmt(long ms)
        {
            if (ms < 0) ms = 0;
            var t = TimeSpan.FromMilliseconds(ms);
            return t.TotalHours >= 1 ? $"{(int)t.TotalHours}:{t.Minutes:00}:{t.Seconds:00}" : $"{t.Minutes:00}:{t.Seconds:00}";
        }

        static string FmtDate(DateTime d) => d == default ? "?" : d.ToString("yyyy-MM-dd");

        static string FmtSize(long b)
        {
            if (b >= 1L << 30) return (b / (double)(1L << 30)).ToString("0.00") + " GB";
            if (b >= 1L << 20) return (b / (double)(1L << 20)).ToString("0") + " MB";
            if (b >= 1L << 10) return (b / (double)(1L << 10)).ToString("0") + " KB";
            return b + " B";
        }

        static bool PathEq(string a, string b) => string.Equals(a, b, StringComparison.OrdinalIgnoreCase);
        static string Quote(string s) => "\"" + s + "\"";

        static void SetCue(TextBox tb, string cue) =>
            tb.HandleCreated += (s, e) => SendMessage(tb.Handle, 0x1501 /*EM_SETCUEBANNER*/, (IntPtr)1, cue);

        [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)]
        static extern int StrCmpLogicalW(string a, string b);

        [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)]
        static extern int SetWindowTheme(IntPtr hwnd, string app, string idList);

        [DllImport("dwmapi.dll")]
        static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int value, int size);

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wParam, string lParam);

        [DllImport("user32.dll")]
        static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wParam, IntPtr lParam);
    }

    sealed class DarkColors : ProfessionalColorTable
    {
        static readonly Color Bg = Color.FromArgb(32, 32, 32);
        static readonly Color Hi = Color.FromArgb(60, 60, 60);
        static readonly Color Border = Color.FromArgb(70, 70, 70);
        public override Color MenuStripGradientBegin => Bg;
        public override Color MenuStripGradientEnd => Bg;
        public override Color ToolStripDropDownBackground => Bg;
        public override Color ImageMarginGradientBegin => Bg;
        public override Color ImageMarginGradientMiddle => Bg;
        public override Color ImageMarginGradientEnd => Bg;
        public override Color MenuItemSelected => Hi;
        public override Color MenuItemBorder => Hi;
        public override Color MenuBorder => Border;
        public override Color MenuItemSelectedGradientBegin => Hi;
        public override Color MenuItemSelectedGradientEnd => Hi;
        public override Color MenuItemPressedGradientBegin => Hi;
        public override Color MenuItemPressedGradientMiddle => Hi;
        public override Color MenuItemPressedGradientEnd => Hi;
        public override Color SeparatorDark => Border;
        public override Color SeparatorLight => Border;
        public override Color StatusStripGradientBegin => Color.FromArgb(24, 24, 24);
        public override Color StatusStripGradientEnd => Color.FromArgb(24, 24, 24);
        public override Color CheckBackground => Hi;
        public override Color CheckSelectedBackground => Border;
        public override Color CheckPressedBackground => Border;
    }
}
