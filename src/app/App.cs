// Winterland.exe - управление сценой: включить, отключить и вернуть как было, об авторе и проекте, удаление
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;

static class Program {
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int c);
    static string L(string ru, string en) { return Core.L(ru, en); }

    [STAThread] static int Main(string[] a) {
        bool un = Array.IndexOf(a, "--uninstall") >= 0 && !Core.Packaged;
        if (Array.IndexOf(a, "--off") >= 0) { Core.SetAutorun(false, Core.MyDir); return Core.Stop() ? 0 : 1; }      // из меню значка у часов
        if (un && Array.IndexOf(a, "--silent") >= 0) { Core.Uninstall(Core.MyDir); return 0; }
#if RENDER
        if (a.Length > 1 && a[0] == "--render") { Frame.Shot(un ? Remove() : Control(), a[1]); return 0; }
#endif
        bool first; using (var m = new Mutex(true, @"Local\Winterland.App", out first)) {
            if (!first && !un) { foreach (Process p in Process.GetProcessesByName("Winterland")) if (p.MainWindowHandle != IntPtr.Zero) { ShowWindow(p.MainWindowHandle, 9); SetForegroundWindow(p.MainWindowHandle); } return 0; }
            new Application().Run(un ? Remove() : Control()); return 0;
        }
    }

    static string Tip(string pic, string head, string text) { return "<DockPanel Margin='0,0,0,17'><Grid Width='40' Height='38' DockPanel.Dock='Left' Margin='0,0,12,0'>" + pic + "</Grid><StackPanel VerticalAlignment='Center'><TextBlock FontWeight='SemiBold' Text='" + head + "'/><TextBlock FontSize='12.5' Foreground='{DynamicResource Dim}' Text='" + text + "'/></StackPanel></DockPanel>"; }

    static Frame Control() {
        var f = new Frame(800, 672);
        var p = (FrameworkElement)Frame.Parse(@"
<Grid @NS Margin='32,0,32,38'><Grid.RowDefinitions><RowDefinition Height='206'/><RowDefinition/></Grid.RowDefinitions>
  <StackPanel VerticalAlignment='Bottom' Margin='2,0,0,14'>
    <TextBlock Text='Winterland' FontFamily='Segoe Print' FontWeight='Bold' FontSize='50' Margin='0,0,0,-12'><TextBlock.Effect><DropShadowEffect BlurRadius='16' ShadowDepth='0' Color='#0B1B33' Opacity='1'/></TextBlock.Effect></TextBlock>
    <TextBlock FontSize='16' Text='" + L("Живая зима на рабочем столе", "A living winter on your desktop") + @"'><TextBlock.Effect><DropShadowEffect BlurRadius='10' ShadowDepth='0' Color='#0B1B33' Opacity='1'/></TextBlock.Effect></TextBlock></StackPanel>
  <Grid Grid.Row='1' x:Name='Parts' Margin='0,0,0,34'><Grid.ColumnDefinitions><ColumnDefinition Width='1.06*'/><ColumnDefinition Width='18'/><ColumnDefinition/></Grid.ColumnDefinitions>
    <StackPanel>
      <Border Style='{DynamicResource Card}'><StackPanel>
        <StackPanel Orientation='Horizontal' Margin='0,2,0,12'><Ellipse x:Name='Dot' Width='12' Height='12' Margin='0,2,10,0'/><TextBlock x:Name='State' FontSize='16' FontWeight='SemiBold'/></StackPanel>
        <Button x:Name='Power' Style='{DynamicResource Big}'><TextBlock x:Name='PowerText' FontSize='16.5' FontWeight='SemiBold' TextAlignment='Center' TextWrapping='NoWrap'/></Button>
        <CheckBox x:Name='Auto' Margin='2,14,0,0' Content='" + L("Запускать вместе с Windows", "Start with Windows") + @"'/></StackPanel></Border>
      <Border Style='{DynamicResource Card}' Margin='0,14,0,0'><StackPanel>
        <TextBlock Style='{DynamicResource H}' Text='" + L("О проекте", "About") + @"'/>
        <TextBlock Foreground='{DynamicResource Dim}' FontSize='13' Text='" + L("Зима, которая живёт своей жизнью и замечает тебя. Обои и настройки Windows не меняются.", "A winter with a life of its own that notices you. Your wallpaper and Windows settings stay untouched.") + @"'/>
        <TextBlock Margin='0,8,0,10'><Run Foreground='{DynamicResource Dim}' Text='" + L("Автор: ", "Made by ") + @"'/><Run Foreground='{DynamicResource Gold}' FontWeight='SemiBold' Text='Cospamos'/></TextBlock>
        <Grid><Grid.ColumnDefinitions><ColumnDefinition/><ColumnDefinition Width='10'/><ColumnDefinition/></Grid.ColumnDefinitions><Button x:Name='Me' Style='{DynamicResource Soft}' Content='" + L("Автор на GitHub", "Author on GitHub") + @"'/><Button x:Name='Proj' Grid.Column='2' Style='{DynamicResource Soft}' Content='" + L("Страница проекта", "Project page") + @"'/></Grid></StackPanel></Border></StackPanel>
    <Border Grid.Column='2' Style='{DynamicResource Card}' VerticalAlignment='Stretch'><StackPanel>
      <TextBlock Style='{DynamicResource H}' Text='" + L("Потрогай сам", "Things to try") + @"' Margin='0,0,0,10'/>"
      + Tip("<Path Stroke='#F4FAFE' StrokeThickness='2.6' StrokeStartLineCap='Round' StrokeEndLineCap='Round' Data='M20,3 L20,35 M6,11 L34,27 M34,11 L6,27 M16,5 L20,9 L24,5 M16,33 L20,29 L24,33 M6,16 L11,14 L10,8 M34,22 L29,24 L30,30 M34,16 L29,14 L30,8 M6,22 L11,24 L10,30'/>", L("Снег", "Snow"), L("Поводи по нему мышкой", "Run your mouse over it"))
      + Tip("<Path Fill='#7A4A2E' Data='M18,32 L22,32 L22,38 L18,38 Z'/><Path Fill='#2F9E62' Data='M20,2 L29,14 L25,14 L33,24 L28,24 L37,34 L3,34 L12,24 L7,24 L15,14 L11,14 Z'/><Path Fill='#F4FAFE' Data='M20,2 L26,10 L20,8 L14,10 Z M8,23 L14,20 L20,23 L26,20 L32,23 L27,24 L13,24 Z'/><Path Fill='#FFD166' Data='M15,28 A2,2 0 1 0 15.1,28 Z M25,29 A2,2 0 1 0 25.1,29 Z M20,14 A2,2 0 1 0 20.1,14 Z'/>", L("Ёлка", "Christmas tree"), L("Кликни. А потом ещё раз", "Click it. Then once more"))
      + Tip("<Path Fill='#E8433F' Data='M5,18 L35,18 L35,37 L5,37 Z'/><Path Fill='#C22B33' Data='M3,12 L37,12 L37,19 L3,19 Z'/><Path Fill='#FFD166' Data='M17,12 L23,12 L23,37 L17,37 Z'/><Path Stroke='#FFD166' StrokeThickness='3' Data='M20,12 C8,12 8,1 14,3 C18,4 20,12 20,12 C20,12 22,4 26,3 C32,1 32,12 20,12'/>", L("Подарки", "Gifts"), L("Любят настойчивых", "They like persistence"))
      + Tip("<Ellipse Width='30' Height='30' Fill='#FAF4DE'/><Ellipse Width='8' Height='8' Margin='-8,-6,0,0' Fill='#E9E1C8'/><Ellipse Width='6' Height='6' Margin='12,10,0,0' Fill='#E9E1C8'/>", L("Луна и солнце", "Moon and sun"), L("Думаешь, не дотянешься?", "Think you can\u2019t reach them?"))
      + Tip("<Path Fill='#7A4A2E' Data='M6,18 L6,36 L34,36 L34,18 L20,6 Z'/><Path Fill='#F4FAFE' Data='M1,20 L20,2 L39,20 L35,23 L20,9 L5,23 Z'/><Rectangle Width='9' Height='9' Margin='0,14,0,0' Fill='#FFD166'/>", L("Домики", "Cabins"), L("Постучись", "Knock knock")) + @"
      <TextBlock Foreground='{DynamicResource Gold}' FontSize='13' Text='" + L("Что будет - не скажем. И это не всё.", "We won\u2019t say what happens. And there is more.") + @"'/>
    </StackPanel></Border></Grid>
  <DockPanel Grid.Row='1' VerticalAlignment='Bottom' Margin='-4,0,0,-2' LastChildFill='False'><TextBlock DockPanel.Dock='Right' Foreground='{DynamicResource Dim}' FontSize='12.5' Margin='0,4,4,0' Text='" + L("версия ", "version ") + Core.Version + @"'/><Button x:Name='Un' Style='{DynamicResource Link}' Content='" + L("Удалить Winterland с компьютера", "Uninstall Winterland") + @"'/></DockPanel>
</Grid>");
        var dot = (Ellipse)p.FindName("Dot"); var state = (TextBlock)p.FindName("State"); var power = (Button)p.FindName("Power"); var pt = (TextBlock)p.FindName("PowerText"); var auto = (CheckBox)p.FindName("Auto"); string dir = Core.MyDir; bool busy = false, on = Core.Running();
        Action look = delegate {
            Frame.Swap(state, on ? L("Зима включена", "Winter is on") : L("Зима выключена, всё как было", "Winter is off, all as before")); Frame.Swap(pt, on ? L("Отключить и вернуть как было", "Turn off and restore") : L("Включить зиму", "Turn winter on"));
            dot.Fill = new SolidColorBrush(on ? Color.FromRgb(110, 235, 140) : Color.FromRgb(140, 160, 176));
        };
        auto.IsChecked = Core.WantAutorun; look();
        auto.Click += delegate { Core.WantAutorun = auto.IsChecked == true; if (!on || Core.SetAutorun(Core.WantAutorun, dir)) return; auto.IsChecked = Core.WantAutorun = false; Frame.Swap(state, L("Разреши автозапуск в настройках Windows", "Allow startup in Windows settings")); Core.Browse("ms-settings:startupapps"); };
        power.Click += async delegate {
            if (busy) return; busy = true; power.IsEnabled = false; bool want = !on; string err = null; Frame.Swap(pt, want ? L("Наметает снег...", "Snow is falling...") : L("Снег тает...", "Snow is melting..."));
            try {
                if (want) { int r = await Task.Run(() => Core.Start(dir)); if (r != 0) err = L("Сцена не запустилась. Нужна видеокарта с DirectX 11.", "The scene did not start. A DirectX 11 graphics card is required."); else if (!Core.SetAutorun(Core.WantAutorun, dir) && Core.WantAutorun) auto.IsChecked = Core.WantAutorun = false; }
                else { Core.SetAutorun(false, dir); if (!await Task.Run(() => Core.Stop())) err = L("Не удалось остановить сцену.", "Could not stop the scene."); }
            } catch (Exception e) { err = e.Message; }
            on = Core.Running(); look(); if (err != null) Frame.Swap(state, err); busy = false; power.IsEnabled = true;
        };
        // сцену могли включить или закрыть без нас
        var poll = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromSeconds(2) }; poll.Tick += delegate { if (!busy && Core.Running() != on) { on = !on; look(); } }; poll.Start();
        ((Button)p.FindName("Me")).Click += delegate { Core.Browse(Core.AuthorUrl); }; ((Button)p.FindName("Proj")).Click += delegate { Core.Browse(Core.ProjectUrl); };
        ((Button)p.FindName("Un")).Click += delegate { if (Core.Packaged) Core.Browse("ms-settings:appsfeatures"); else if (!busy) { poll.Stop(); f.Show(RemovePage(f)); } };
        if (Core.FirstRun() && !on) { var go = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromSeconds(1.4) }; go.Tick += delegate { go.Stop(); if (!on && !busy) power.RaiseEvent(new RoutedEventArgs(Button.ClickEvent)); }; go.Start(); }
        f.Show(p); return f;
    }

    static Frame Remove() { var f = new Frame(800, 672); f.Show(RemovePage(f)); return f; }
    static FrameworkElement RemovePage(Frame f) {
        var p = (FrameworkElement)Frame.Parse(@"
<Grid @NS Margin='32,0'><StackPanel x:Name='Parts' VerticalAlignment='Center' Width='470' Margin='0,170,0,0'>
  <TextBlock x:Name='Head' Style='{DynamicResource H}' FontSize='28' TextAlignment='Center' Text='" + L("Растопить снег?", "Melt the snow?") + @"'/>
  <TextBlock x:Name='Text' TextAlignment='Center' FontSize='15' Margin='0,4,0,22' Text='" + L("Winterland удалится полностью. Рабочий стол останется таким, каким был до установки.", "Winterland will be removed completely. Your desktop will be just as it was before.") + @"'/>
  <Button x:Name='Go' Style='{DynamicResource Big}' Content='" + L("Удалить", "Uninstall") + @"'/>
  <Button x:Name='Keep' Style='{DynamicResource Soft}' Margin='0,14,0,0' Height='44' Content='" + L("Оставить зиму", "Keep the winter") + @"'/></StackPanel></Grid>");
        var go = (Button)p.FindName("Go"); var keep = (Button)p.FindName("Keep"); var head = (TextBlock)p.FindName("Head"); var text = (TextBlock)p.FindName("Text"); bool done = false;
        keep.Click += delegate { f.Close(); };
        go.Click += async delegate {
            if (done) { f.Close(); return; } f.Locked = true; go.IsEnabled = keep.IsEnabled = false; Frame.Swap(head, L("Снег тает...", "Melting...")); string err = null;
            try { await Task.Run(() => Core.Uninstall(Core.MyDir)); } catch (Exception e) { err = e.Message; }
            f.Locked = false; done = true; go.IsEnabled = true; keep.Visibility = Visibility.Collapsed; go.Content = L("Закрыть", "Close"); Frame.Swap(head, err == null ? L("До новой зимы!", "See you next winter!") : L("Не получилось", "Something went wrong")); Frame.Swap(text, err ?? L("Всё удалено, рабочий стол как прежде.", "Everything is removed, your desktop is as before."));
        };
        return p;
    }
}
