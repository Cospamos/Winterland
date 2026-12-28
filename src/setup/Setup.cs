// WinterlandSetup.exe - установщик. Права администратора не нужны: ставится в папку пользователя.
//   /silent - без окна, /nostart - не запускать сцену, /noautorun - без автозапуска, /dir=путь - другая папка
using System;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Animation;
using System.Windows.Shapes;

static class Program {
    static string L(string ru, string en) { return Core.L(ru, en); }

    [STAThread] static int Main(string[] a) {
        string dir = Core.DefaultDir; bool silent = false, start = true, auto = true;
        foreach (string s in a) { string t = s.ToLowerInvariant(); if (t == "/silent") silent = true; else if (t == "/nostart") start = false; else if (t == "/noautorun") auto = false; else if (t.StartsWith("/dir=")) dir = System.IO.Path.GetFullPath(s.Substring(5).Trim('"')); }
        if (silent) { try { Core.Install(dir, auto, false, null); return start ? Core.Start(dir) : 0; } catch (Exception) { return 1; } }
        var f = new Frame(660, 640); f.Show(First(f, dir));
#if RENDER
        if (a.Length > 1 && a[0] == "--render") { if (a.Length > 2) f = Ready(dir); Frame.Shot(f, a[1]); return 0; }
#endif
        new Application().Run(f); return 0;
    }
#if RENDER
    static Frame Ready(string dir) { var f = new Frame(660, 640); f.Show(Last(f, dir, 0)); return f; }
#endif
    const string Title = @"<TextBlock Text='Winterland' FontFamily='Segoe Print' FontWeight='Bold' FontSize='50' TextAlignment='Center' Margin='0,0,0,-10'><TextBlock.Effect><DropShadowEffect BlurRadius='16' ShadowDepth='0' Color='#0B1B33' Opacity='1'/></TextBlock.Effect></TextBlock>";

    static FrameworkElement First(Frame f, string dir) {
        var p = (FrameworkElement)Frame.Parse(@"
<Grid @NS Margin='32,0'><StackPanel x:Name='Parts' VerticalAlignment='Top' Width='480' Margin='0,206,0,0'>" + Title + @"
  <TextBlock TextAlignment='Center' FontSize='15.5' Margin='0,4,0,20' Text='" + L("Живая зима на рабочем столе. Её можно трогать, а что из этого выйдет, узнаешь сам.", "A living winter on your desktop. You can touch it, and what happens next is for you to find out.") + @"'/>
  <Border Style='{DynamicResource Card}'><StackPanel>
    <CheckBox x:Name='Auto' IsChecked='True' Content='" + L("Запускать вместе с Windows", "Start with Windows") + @"'/>
    <CheckBox x:Name='Desk' Margin='0,10,0,0' Content='" + L("Ярлык на рабочем столе", "Desktop shortcut") + @"'/>
    <TextBlock Margin='0,12,0,0' FontSize='12.5' Foreground='{DynamicResource Dim}' Text='" + L("Обои и настройки Windows не меняются. Отключить или удалить можно в любой момент.", "Your wallpaper and Windows settings stay untouched. Turn it off or remove it at any time.") + @"'/></StackPanel></Border>
  <Grid Margin='0,20,0,0'><Button x:Name='Go' Style='{DynamicResource Big}' Content='" + L("Установить", "Install") + @"'/>
    <Grid x:Name='Load' Opacity='0' IsHitTestVisible='False' Height='62'><Border Height='22' CornerRadius='11' Background='#55102A45' BorderBrush='#66BFE6FF' BorderThickness='1'/><Rectangle x:Name='Bar' Height='16' RadiusX='8' RadiusY='8' Width='0' HorizontalAlignment='Left' Margin='3,0'><Rectangle.Fill><LinearGradientBrush StartPoint='0,0' EndPoint='1,0'><GradientStop Color='#E8433F' Offset='0'/><GradientStop Color='#FFD166' Offset='.55'/><GradientStop Color='#6EEB8C' Offset='1'/></LinearGradientBrush></Rectangle.Fill></Rectangle></Grid></Grid>
  <TextBlock x:Name='Note' TextAlignment='Center' FontSize='12.5' Foreground='{DynamicResource Dim}' Margin='0,10,0,0'/></StackPanel></Grid>");
        var go = (Button)p.FindName("Go"); var note = (TextBlock)p.FindName("Note"); var load = (Grid)p.FindName("Load"); var bar = (Rectangle)p.FindName("Bar"); note.Text = L("Автор: Cospamos · версия ", "Made by Cospamos · version ") + Core.Version;
        go.Click += async delegate {
            f.Locked = true; go.IsHitTestVisible = false; bool auto = ((CheckBox)p.FindName("Auto")).IsChecked == true, desk = ((CheckBox)p.FindName("Desk")).IsChecked == true; string err = null; int code = 0;
            go.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(0, TimeSpan.FromSeconds(.25))); load.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(1, TimeSpan.FromSeconds(.35))); Frame.Swap(note, L("Наметает снег...", "Snow is falling..."));
            Action<double> step = v => f.Dispatcher.BeginInvoke((Action)(() => bar.BeginAnimation(FrameworkElement.WidthProperty, new DoubleAnimation(Math.Max(16, 474 * v), TimeSpan.FromSeconds(.5)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } })));
            try { await Task.Run(() => Core.Install(dir, auto, desk, v => step(v * .8))); code = await Task.Run(() => Core.Start(dir)); step(1); await Task.Delay(650); } catch (Exception e) { err = e.Message; }
            f.Locked = false;
            if (err == null) { f.Show(Last(f, dir, code)); return; }
            go.IsHitTestVisible = true; go.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(1, TimeSpan.FromSeconds(.3))); load.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(0, TimeSpan.FromSeconds(.25))); Frame.Swap(note, L("Не получилось: ", "Something went wrong: ") + err);
        };
        return p;
    }
    static FrameworkElement Last(Frame f, string dir, int code) {
        string head = code == 0 ? L("Зима пришла!", "Winter is here!") : L("Установлено, но зима не началась", "Installed, but winter did not start"), text = code == 0 ? L("Сверни окна и загляни на рабочий стол. Там всё живое: кликай, трогай, пробуй.", "Minimize your windows and look at the desktop. Everything is alive: click, touch, try things.") : L("Для сцены нужна видеокарта с DirectX 11.", "The scene needs a DirectX 11 graphics card.");
        var p = (FrameworkElement)Frame.Parse(@"
<Grid @NS Margin='32,0'><StackPanel x:Name='Parts' VerticalAlignment='Top' Width='480' Margin='0,264,0,0'>
  <TextBlock Style='{DynamicResource H}' FontSize='32' TextAlignment='Center' Text='" + head + @"'/>
  <TextBlock TextAlignment='Center' FontSize='15.5' Margin='0,6,0,28' Text='" + text + @"'/>
  <Button x:Name='Open' Style='{DynamicResource Big}' Content='" + L("Открыть Winterland", "Open Winterland") + @"'/>
  <Button x:Name='Bye' Style='{DynamicResource Soft}' Margin='0,14,0,0' Height='44' Content='" + L("Закрыть", "Close") + @"'/></StackPanel></Grid>");
        ((Button)p.FindName("Open")).Click += delegate { Core.OpenApp(dir); f.Close(); }; ((Button)p.FindName("Bye")).Click += delegate { f.Close(); }; return p;
    }
}
