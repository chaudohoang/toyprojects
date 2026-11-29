// PhimTool.exe — mở giao diện lay_link_tap_ui.pyw bằng pythonw.
//
// Chỉ là lối vào để QuickLauncher (và người dùng) có một file .exe có icon; code thật vẫn là
// các file .py cạnh nó, nên sửa .py xong mở lại là có hiệu lực, không phải build lại exe.
// Biên dịch bằng build.bat (csc của .NET Framework 4, có sẵn trong Windows).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Windows.Forms;

[assembly: AssemblyTitle("Phim Tool")]
[assembly: AssemblyProduct("Phim Tool")]
[assembly: AssemblyDescription("Lấy link và tải các tập phim (phimvn2, tvhay/tvphim, motchill)")]
[assembly: AssemblyVersion("1.0.0.0")]
[assembly: AssemblyFileVersion("1.0.0.0")]

static class Program
{
    const string Script = "lay_link_tap_ui.pyw";
    const string ErrLog = "phim-tool-loi.log";      // .pyw ghi lỗi (stderr) vào đây khi chạy bằng pythonw

    [STAThread]
    static int Main(string[] args)
    {
        string dir = AppDomain.CurrentDomain.BaseDirectory;
        string script = Path.Combine(dir, Script);
        if (!File.Exists(script))
            return Fail("Không thấy " + Script + " cạnh PhimTool.exe:\n" + dir);

        string py = FindPythonw();
        if (py == null)
            return Fail("Không tìm thấy Python (pythonw.exe / pyw.exe).\n\n" +
                        "Cài Python 3 rồi chạy:  pip install httpx[http2]");

        var psi = new ProcessStartInfo(py, "\"" + script + "\"");
        psi.WorkingDirectory = dir;
        psi.UseShellExecute = false;
        psi.EnvironmentVariables["PHIMTOOL_LOG"] = "1";   // .pyw ghi stderr vào ErrLog dù có console hay không
        Process p;
        try { p = Process.Start(psi); }
        catch (Exception e) { return Fail("Không chạy được " + py + ":\n" + e.Message); }

        // pythonw không có cửa sổ console: thiếu thư viện (httpx...) thì nó thoát ngay mà không báo
        // gì. Đợi vài giây; thoát kèm mã lỗi thì đọc log lỗi và hiện ra.
        if (p.WaitForExit(6000) && p.ExitCode != 0)
        {
            string log = Path.Combine(dir, ErrLog);
            string msg = "(không có " + ErrLog + ")";
            try { if (File.Exists(log)) msg = Tail(File.ReadAllText(log), 1500); } catch { }
            return Fail("Giao diện thoát ngay (mã " + p.ExitCode + ").\n\n" + msg);
        }
        return 0;
    }

    // pythonw.exe trong PATH (ưu tiên bản cài thật, sau đó tới alias trong WindowsApps), rồi pyw.exe,
    // rồi các chỗ cài mặc định.
    static string FindPythonw()
    {
        var real = new List<string>();
        var alias = new List<string>();
        foreach (string d in (Environment.GetEnvironmentVariable("PATH") ?? "").Split(';'))
        {
            string x = Environment.ExpandEnvironmentVariables(d.Trim().Trim('"'));
            if (x.Length > 0) (IsAlias(x) ? alias : real).Add(x);
        }
        var ordered = new List<string>(real);
        ordered.AddRange(alias);
        foreach (string name in new[] { "pythonw.exe", "pyw.exe" })
            foreach (string d in ordered)
            {
                string f = Path.Combine(d, name);
                if (File.Exists(f)) return f;
            }
        string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        string winPyw = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "pyw.exe");
        if (File.Exists(winPyw)) return winPyw;
        foreach (string root in new[] { Path.Combine(local, @"Python"), Path.Combine(local, @"Programs\Python") })
        {
            if (!Directory.Exists(root)) continue;
            var found = new List<string>(Directory.GetDirectories(root));
            found.Sort();
            found.Reverse();                                        // bản mới nhất trước
            foreach (string d in found)
            {
                string f = Path.Combine(d, "pythonw.exe");
                if (File.Exists(f)) return f;
            }
        }
        return null;
    }

    static bool IsAlias(string dir)
    {
        return dir.IndexOf(@"\Microsoft\WindowsApps", StringComparison.OrdinalIgnoreCase) >= 0;
    }

    static string Tail(string s, int max)
    {
        s = s.Trim();
        return s.Length <= max ? s : "…" + s.Substring(s.Length - max);
    }

    static int Fail(string msg)
    {
        MessageBox.Show(msg, "Phim Tool", MessageBoxButtons.OK, MessageBoxIcon.Error);
        return 1;
    }
}
