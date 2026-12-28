// Winterland: общая часть программы и установщика - запуск и остановка сцены, автозапуск, установка и удаление
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using Microsoft.Win32;

[assembly: AssemblyCompany("Cospamos")]
[assembly: AssemblyProduct("Winterland")]
[assembly: AssemblyCopyright("Cospamos, https://github.com/Cospamos")]
[assembly: AssemblyVersion("1.0.0.0")]
[assembly: AssemblyFileVersion("1.0.0.0")]

static class Core {
    public const string Version = "1.0.0", Author = "Cospamos", AuthorUrl = "https://github.com/Cospamos", ProjectUrl = "https://github.com/Cospamos/Winterland";
    const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run", UninstKey = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\Winterland", OwnKey = @"Software\Winterland";
    const string SceneMutex = @"Local\Winterland.Scene", StopEvent = @"Local\Winterland.Stop";

    // язык сам: Windows на русском - русский, любой другой - английский
#if RENDER
    static readonly bool Ru = Environment.GetEnvironmentVariable("WL_RU") != null;
#else
    static readonly bool Ru = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "ru";
#endif
    public static string L(string ru, string en) { return Ru ? ru : en; }

    public static string DefaultDir { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Programs\Winterland"); } }
    public static string MyDir { get { return Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location); } }
    static string Scene(string dir) { return Path.Combine(dir, "WinterlandScene.exe"); }
    static string App(string dir) { return Path.Combine(dir, "Winterland.exe"); }

    // ---------------------------------------------------------------- пакет из Microsoft Store: своя папка только для чтения, автозапуск и удаление ведёт Windows
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int GetCurrentPackageFullName(ref int n, StringBuilder s);
    public static readonly bool Packaged = InPackage();
    static bool InPackage() { try { int n = 0; return GetCurrentPackageFullName(ref n, null) != 15700; } catch (EntryPointNotFoundException) { return false; } }

    // ---------------------------------------------------------------- сцена
    public static bool Running() {
        try { Mutex m; if (!Mutex.TryOpenExisting(SceneMutex, out m)) return false; m.Dispose(); return true; } catch (UnauthorizedAccessException) { return true; }
    }
    /// <summary>0 - работает; иначе код, с которым сцена закрылась сама</summary>
    public static int Start(string dir) {
        if (Running()) return 0;
        using (Process p = Process.Start(new ProcessStartInfo(Scene(dir)) { UseShellExecute = false, WorkingDirectory = dir })) {
            if (p.WaitForExit(3000)) return p.ExitCode == 5 ? 0 : p.ExitCode == 0 ? -1 : p.ExitCode;
            return 0;
        }
    }
    public static bool Stop() {
        for (int i = 0; i < 80 && Running(); i++) {
            if (i % 20 == 0) try { EventWaitHandle e; if (EventWaitHandle.TryOpenExisting(StopEvent, out e)) { e.Set(); e.Dispose(); } } catch (UnauthorizedAccessException) { }
            Thread.Sleep(100);
        }
        // мьютекс исчезает чуть раньше процесса, а файл занят до самого конца
        foreach (Process p in Process.GetProcessesByName("WinterlandScene")) try { if (!p.WaitForExit(4000)) { p.Kill(); p.WaitForExit(2000); } } catch (Exception) { }
        return !Running();
    }

    // ---------------------------------------------------------------- автозапуск: желание хранится отдельно, чтобы "отключить" убирало всё, а "включить" возвращало
    public static bool WantAutorun {
        get { using (RegistryKey k = Registry.CurrentUser.OpenSubKey(OwnKey)) return k == null || !(k.GetValue("Autorun") is int) || (int)k.GetValue("Autorun") != 0; }
        set { using (RegistryKey k = Registry.CurrentUser.CreateSubKey(OwnKey)) k.SetValue("Autorun", value ? 1 : 0); }
    }
    /// <summary>false - автозапуск запретил сам пользователь в настройках Windows, и включить его может только он</summary>
    public static bool SetAutorun(bool on, string dir) {
        if (Packaged) return StoreTask.Set(on);
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(RunKey)) if (on) k.SetValue("Winterland", "\"" + Scene(dir) + "\""); else k.DeleteValue("Winterland", false);
        return true;
    }
    /// <summary>Первый запуск из Store: установщика там нет, поэтому зиму включает сама программа</summary>
    public static bool FirstRun() {
        if (!Packaged) return false;
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(OwnKey)) { if (k.GetValue("Seen") != null) return false; k.SetValue("Seen", 1); return true; }
    }

    // ---------------------------------------------------------------- установка
    public static void Install(string dir, bool autorun, bool desktop, Action<double> progress) {
        CloseApp(dir); if (!Stop()) throw new IOException(L("Не удалось остановить прошлую версию.", "Could not stop the previous version."));
        Directory.CreateDirectory(dir); var files = new List<string>(); long total = 0;
        using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip"))
        using (var zip = new ZipArchive(s, ZipArchiveMode.Read)) {
            int n = 0;
            foreach (ZipArchiveEntry e in zip.Entries) {
                n++; if (e.Name == "") continue; string rel = e.FullName.Replace('/', '\\'), path = Path.Combine(dir, rel);
                Directory.CreateDirectory(Path.GetDirectoryName(path)); using (Stream a = e.Open()) using (Stream b = File.Create(path)) a.CopyTo(b);
                files.Add(rel); total += e.Length; if (progress != null) progress(n / (double)zip.Entries.Count);
            }
        }
        File.WriteAllLines(Path.Combine(dir, "files.txt"), files);
        Shortcut(MenuLink, dir); if (desktop) Shortcut(DeskLink, dir);
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(UninstKey)) {
            k.SetValue("DisplayName", "Winterland"); k.SetValue("DisplayVersion", Version); k.SetValue("Publisher", Author); k.SetValue("DisplayIcon", App(dir)); k.SetValue("InstallLocation", dir); k.SetValue("URLInfoAbout", ProjectUrl);
            k.SetValue("UninstallString", "\"" + App(dir) + "\" --uninstall"); k.SetValue("QuietUninstallString", "\"" + App(dir) + "\" --uninstall --silent"); k.SetValue("EstimatedSize", (int)(total / 1024)); k.SetValue("NoModify", 1); k.SetValue("NoRepair", 1);
        }
        WantAutorun = autorun; SetAutorun(autorun, dir);
    }
    // удаляем только то, что сами положили
    public static void Uninstall(string dir) {
        CloseApp(dir); Stop(); SetAutorun(false, dir);
        foreach (string l in new[] { MenuLink, DeskLink }) if (File.Exists(l)) File.Delete(l);
        Registry.CurrentUser.DeleteSubKeyTree(UninstKey, false); Registry.CurrentUser.DeleteSubKeyTree(OwnKey, false);
        string list = Path.Combine(dir, "files.txt"), me = Assembly.GetExecutingAssembly().Location; if (!File.Exists(list)) return;
        var files = new List<string>(File.ReadAllLines(list)); files.AddRange(new[] { "scene.sav", "winterland.log", "files.txt" }); var dirs = new HashSet<string>();
        foreach (string f in files) {
            string p = Path.GetFullPath(Path.Combine(dir, f)); if (!p.StartsWith(Path.GetFullPath(dir) + "\\", StringComparison.OrdinalIgnoreCase)) continue;
            if (!string.Equals(p, me, StringComparison.OrdinalIgnoreCase) && File.Exists(p)) try { File.Delete(p); } catch (IOException) { } catch (UnauthorizedAccessException) { }
            string d = Path.GetDirectoryName(p); if (!string.Equals(d, Path.GetFullPath(dir), StringComparison.OrdinalIgnoreCase)) dirs.Add(d);
        }
        foreach (string d in dirs) try { Directory.Delete(d); } catch (IOException) { }
        // сама программа ещё запущена: её файл и пустую папку убирает cmd сразу после выхода
        Process.Start(new ProcessStartInfo("cmd.exe", "/d /c ping -n 3 127.0.0.1 >nul & del /q \"" + me + "\" & rmdir \"" + dir + "\"") { UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = Path.GetTempPath() });
    }

    static string MenuLink { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs), "Winterland.lnk"); } }
    static string DeskLink { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Winterland.lnk"); } }
    static void Shortcut(string link, string dir) {
        dynamic sh = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell")); dynamic s = sh.CreateShortcut(link);
        s.TargetPath = App(dir); s.WorkingDirectory = dir; s.Description = L("Живая зима на рабочем столе", "A living winter on your desktop"); s.Save();
    }
    static void CloseApp(string dir) {
        int me = Process.GetCurrentProcess().Id;
        foreach (Process p in Process.GetProcessesByName("Winterland")) try {
            if (p.Id == me || !string.Equals(p.MainModule.FileName, App(dir), StringComparison.OrdinalIgnoreCase)) continue;
            p.CloseMainWindow(); if (!p.WaitForExit(3000)) { p.Kill(); p.WaitForExit(2000); }
        } catch (Exception) { }
    }
    public static void OpenApp(string dir) { Process.Start(new ProcessStartInfo(App(dir)) { UseShellExecute = false, WorkingDirectory = dir }); }
    public static void Browse(string url) { try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch (Exception) { } }
}

// отдельный класс, чтобы вне пакета части WinRT даже не загружались
static class StoreTask {
    public static bool Set(bool on) { return System.Threading.Tasks.Task.Run(() => Change(on)).Result; }
    static T Wait<T>(Windows.Foundation.IAsyncOperation<T> o) { while (o.Status == Windows.Foundation.AsyncStatus.Started) Thread.Sleep(10); return o.GetResults(); }
    static bool Change(bool on) {
        var t = Wait(Windows.ApplicationModel.StartupTask.GetAsync("Winterland"));
        if (!on) { t.Disable(); return true; }
        var s = t.State; if (s == Windows.ApplicationModel.StartupTaskState.Disabled) s = Wait(t.RequestEnableAsync());
        return s != Windows.ApplicationModel.StartupTaskState.DisabledByUser && s != Windows.ApplicationModel.StartupTaskState.DisabledByPolicy && s != Windows.ApplicationModel.StartupTaskState.Disabled;
    }
}
