#nullable disable   // shared verbatim with Quick Launcher / Kit Helper (net48, no nullable context)
using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Threading;

namespace CharlieTheSlave
{
    // Keeps the floating icon visible when it sits on the taskbar.
    //
    // 1. Both are topmost windows, and among those the last one activated wins: one click on the
    //    taskbar would bury the icon. So it is raised again at once, through a WinEvent hook, when
    //    a window comes to the front (EVENT_SYSTEM_FOREGROUND) or takes the mouse
    //    (EVENT_SYSTEM_CAPTURESTART, which a click on the taskbar fires even when the taskbar was in
    //    front already). A 200 ms timer is the backstop; it only calls SetWindowPos when a taskbar
    //    really is above the icon (a short walk up the z-order), so it costs next to nothing.
    //
    // 2. While the Start menu, Search or another shell flyout is open, Windows moves the taskbar
    //    into a higher z-band (GetWindowBand: 6 instead of the desktop's 1), above every ordinary
    //    topmost window, and no app without UIAccess can get above it. It also STAYS there when Start
    //    is closed by clicking the taskbar, until some other window is activated. So whenever the
    //    taskbar under the icon is in a raised band (or, if GetWindowBand is missing, a shell
    //    flyout - a Windows.UI.Core.CoreWindow - has the foreground) the icon steps off the taskbar
    //    into the work area, where it is drawn normally, and steps back once the band is back to 1.
    //    The move goes around WPF's Left/Top and the saved position is only written after a drag,
    //    so the saved position stays the one on the taskbar.
    static class TaskbarZ
    {
        public static void Keep(Window w, Func<bool> overTaskbar)
        {
            var hwnd = IntPtr.Zero;
            bool lifted = false;
            int homeX = 0, homeY = 0, liftX = 0, liftY = 0, liftR = 0, liftB = 0;

            void Check()
            {
                if (hwnd == IntPtr.Zero) hwnd = new WindowInteropHelper(w).Handle;
                if (hwnd == IntPtr.Zero || !w.IsVisible) return;
                if (!lifted && overTaskbar() && GetWindowRect(hwnd, out var r) && TaskbarRaised(r))
                {
                    var wa = System.Windows.Forms.Screen.FromHandle(hwnd).WorkingArea;
                    int x = Math.Max(wa.Left, Math.Min(r.L, wa.Right - (r.R - r.L)));
                    int y = Math.Max(wa.Top, Math.Min(r.T, wa.Bottom - (r.B - r.T)));
                    homeX = r.L; homeY = r.T; liftX = x; liftY = y; liftR = x + (r.R - r.L); liftB = y + (r.B - r.T); lifted = true;
                    SetWindowPos(hwnd, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
                }
                else if (lifted && !TaskbarRaised(new RECT { L = homeX, T = homeY, R = homeX + (liftR - liftX), B = homeY + (liftB - liftY) }))
                {
                    lifted = false;
                    // Dragged somewhere else meanwhile: that is the new place, leave it there.
                    if (GetWindowRect(hwnd, out var r2) && r2.L == liftX && r2.T == liftY)
                        SetWindowPos(hwnd, HWND_TOPMOST, homeX, homeY, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
                }

                if (!lifted && overTaskbar() && TaskbarAbove(hwnd)) BringToTop(w);
            }

            var timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(200) };
            timer.Tick += (s, e) => Check();
            timer.Start();

            // Out-of-context hooks call back on this (the UI) thread through its message loop.
            WinEventProc proc = (hook, ev, h, idObject, idChild, thread, time) =>
            {
                Check();
                if (!lifted && overTaskbar()) BringToTop(w);   // a click on the taskbar: raise unconditionally
            };
            IntPtr handle = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_CAPTURESTART, IntPtr.Zero, proc, 0, 0,
                                            WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
            w.Closed += (s, e) => { timer.Stop(); if (handle != IntPtr.Zero) UnhookWinEvent(handle); GC.KeepAlive(proc); };
            Hooks.Add(proc);   // the delegate must outlive the hook: never let the GC collect it
        }

        static readonly System.Collections.Generic.List<WinEventProc> Hooks = new System.Collections.Generic.List<WinEventProc>();

        public static void BringToTop(Window w)
        {
            var h = new WindowInteropHelper(w).Handle;
            if (h != IntPtr.Zero)
                SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        // Is the taskbar that overlaps this rectangle (main or secondary) above the normal band?
        static bool TaskbarRaised(RECT icon)
        {
            IntPtr main = FindWindowEx(IntPtr.Zero, IntPtr.Zero, "Shell_TrayWnd", null);
            if (main != IntPtr.Zero && Overlaps(main, icon)) return Raised(main);
            for (IntPtr t = FindWindowEx(IntPtr.Zero, IntPtr.Zero, "Shell_SecondaryTrayWnd", null); t != IntPtr.Zero;
                 t = FindWindowEx(IntPtr.Zero, t, "Shell_SecondaryTrayWnd", null))
                if (Overlaps(t, icon)) return Raised(t);
            return false;
        }

        static bool Overlaps(IntPtr t, RECT a) =>
            GetWindowRect(t, out var b) && a.L < b.R && b.L < a.R && a.T < b.B && b.T < a.B;

        static bool bandApiMissing;
        static bool Raised(IntPtr tray)
        {
            if (!bandApiMissing)
            {
                try { if (GetWindowBand(tray, out uint band)) return band > ZBID_DESKTOP; }
                catch (EntryPointNotFoundException) { bandApiMissing = true; }
            }
            return ShellFlyoutOpen();
        }

        // Start, Search, the notification centre and quick settings are all CoreWindows in a shell
        // process. Store apps show in an ApplicationFrameWindow instead, so they do not match.
        static bool ShellFlyoutOpen() => ClassOf(GetForegroundWindow()) == "Windows.UI.Core.CoreWindow";

        // Is a taskbar (main or secondary) anywhere above the icon in the z-order? Topmost windows
        // are few, so the walk is short; the cap only guards against a z-order that changes under us.
        static bool TaskbarAbove(IntPtr h)
        {
            for (int i = 0; i < 64 && h != IntPtr.Zero; i++)
            {
                h = GetWindow(h, GW_HWNDPREV);
                if (h == IntPtr.Zero) break;
                var c = ClassOf(h);
                if (c == "Shell_TrayWnd" || c == "Shell_SecondaryTrayWnd") return true;
            }
            return false;
        }

        static readonly StringBuilder ClassBuf = new StringBuilder(64);
        static string ClassOf(IntPtr h)
        {
            if (h == IntPtr.Zero) return "";
            ClassBuf.Clear();
            GetClassName(h, ClassBuf, ClassBuf.Capacity);
            return ClassBuf.ToString();
        }

        [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }

        static readonly IntPtr HWND_TOPMOST = new IntPtr(-1);
        const uint SWP_NOSIZE = 0x1, SWP_NOMOVE = 0x2, SWP_NOACTIVATE = 0x10;
        const uint GW_HWNDPREV = 3, ZBID_DESKTOP = 1;
        // 0x0003..0x0008: foreground, menu start/end, popup start/end, capture start.
        const uint EVENT_SYSTEM_FOREGROUND = 0x0003, EVENT_SYSTEM_CAPTURESTART = 0x0008;
        const uint WINEVENT_OUTOFCONTEXT = 0x0000, WINEVENT_SKIPOWNPROCESS = 0x0002;

        delegate void WinEventProc(IntPtr hook, uint ev, IntPtr hwnd, int idObject, int idChild, uint thread, uint time);

        [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
        [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
        [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint cmd);
        [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string cls, string title);
        [DllImport("user32.dll")] static extern bool GetWindowBand(IntPtr h, out uint band);   // undocumented, Windows 8+
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
        [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint min, uint max, IntPtr module, WinEventProc proc, uint pid, uint tid, uint flags);
        [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr hook);
    }
}
