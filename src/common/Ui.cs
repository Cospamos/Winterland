// Winterland: новогоднее окно - ночь, гирлянда, снегопад, сугроб; всё появляется и исчезает плавно
using System;
using System.IO;
using System.Reflection;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;

class Frame : Window {
    const string Ns = "xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'";
    const string Styles = @"
<ResourceDictionary " + Ns + @">
  <SolidColorBrush x:Key='Text' Color='#F3F8FC'/><SolidColorBrush x:Key='Dim' Color='#D3E3EE'/><SolidColorBrush x:Key='Gold' Color='#FFD166'/>
  <Style TargetType='TextBlock'><Setter Property='Foreground' Value='{StaticResource Text}'/><Setter Property='FontSize' Value='14'/><Setter Property='TextWrapping' Value='Wrap'/></Style>
  <Style x:Key='H' TargetType='TextBlock'><Setter Property='Foreground' Value='{StaticResource Gold}'/><Setter Property='FontSize' Value='17'/><Setter Property='FontFamily' Value='Segoe Print'/><Setter Property='FontWeight' Value='Bold'/><Setter Property='Margin' Value='0,0,0,6'/></Style>
  <Style x:Key='Card' TargetType='Border'><Setter Property='CornerRadius' Value='18'/><Setter Property='Padding' Value='20,14,20,16'/><Setter Property='Background' Value='#A6102A45'/><Setter Property='BorderBrush' Value='#33BFE6FF'/><Setter Property='BorderThickness' Value='1'/></Style>
  <Style x:Key='Big' TargetType='Button'>
    <Setter Property='Foreground' Value='White'/><Setter Property='FontSize' Value='17'/><Setter Property='FontWeight' Value='SemiBold'/><Setter Property='Cursor' Value='Hand'/><Setter Property='Height' Value='62'/><Setter Property='RenderTransformOrigin' Value='.5,.5'/>
    <Setter Property='RenderTransform'><Setter.Value><ScaleTransform/></Setter.Value></Setter>
    <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'>
      <Grid><Border x:Name='B' Margin='0,5,0,0' CornerRadius='17' BorderThickness='1' BorderBrush='#66FFD9D0'><Border.Background><LinearGradientBrush StartPoint='0,0' EndPoint='0,1'><GradientStop Color='#E8433F' Offset='0'/><GradientStop Color='#A81E2C' Offset='1'/></LinearGradientBrush></Border.Background></Border>
        <Border x:Name='Hi' Margin='0,5,0,0' CornerRadius='17' Background='White' Opacity='0'/>
        <Path Fill='#F4FAFE' Stretch='Fill' Height='22' VerticalAlignment='Top' Margin='-2,0,-2,0' Data='M1,17 C-1,8 5,1 18,1 C70,-1 230,-1 282,1 C295,1 301,8 299,17 C298,22 293,21 290,16 C286,11 278,11 272,15 C262,21 250,17 240,12 C224,8 206,9 194,14 C182,19 170,16 158,11 C142,7 124,8 112,14 C100,20 88,17 76,11 C62,7 46,10 36,15 C28,19 18,13 12,14 C7,15 3,22 1,17 Z'/>
        <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' Margin='14,15,14,0'/></Grid>
      <ControlTemplate.Triggers>
        <Trigger Property='IsMouseOver' Value='True'><Trigger.EnterActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Hi' Storyboard.TargetProperty='Opacity' To='.14' Duration='0:0:.18'/><DoubleAnimation Storyboard.TargetProperty='RenderTransform.ScaleX' To='1.02' Duration='0:0:.18'/><DoubleAnimation Storyboard.TargetProperty='RenderTransform.ScaleY' To='1.02' Duration='0:0:.18'/></Storyboard></BeginStoryboard></Trigger.EnterActions>
          <Trigger.ExitActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Hi' Storyboard.TargetProperty='Opacity' To='0' Duration='0:0:.25'/><DoubleAnimation Storyboard.TargetProperty='RenderTransform.ScaleX' To='1' Duration='0:0:.25'/><DoubleAnimation Storyboard.TargetProperty='RenderTransform.ScaleY' To='1' Duration='0:0:.25'/></Storyboard></BeginStoryboard></Trigger.ExitActions></Trigger>
        <Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.75'/></Trigger>
      </ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter>
  </Style>
  <Style x:Key='Soft' TargetType='Button'>
    <Setter Property='Foreground' Value='{StaticResource Text}'/><Setter Property='FontSize' Value='14'/><Setter Property='Cursor' Value='Hand'/>
    <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'><Grid><Border CornerRadius='12' Background='#2EBFE6FF' BorderBrush='#55BFE6FF' BorderThickness='1'/><Border x:Name='Hi' CornerRadius='12' Background='#FFD166' Opacity='0'/><ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' Margin='14,8'/></Grid>
      <ControlTemplate.Triggers><Trigger Property='IsMouseOver' Value='True'><Trigger.EnterActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Hi' Storyboard.TargetProperty='Opacity' To='.28' Duration='0:0:.18'/></Storyboard></BeginStoryboard></Trigger.EnterActions><Trigger.ExitActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Hi' Storyboard.TargetProperty='Opacity' To='0' Duration='0:0:.25'/></Storyboard></BeginStoryboard></Trigger.ExitActions></Trigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter>
  </Style>
  <Style x:Key='Link' TargetType='Button'>
    <Setter Property='Foreground' Value='{StaticResource Dim}'/><Setter Property='FontSize' Value='12.5'/><Setter Property='Cursor' Value='Hand'/>
    <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'><Border Background='Transparent' Padding='6,4'><ContentPresenter/></Border></ControlTemplate></Setter.Value></Setter>
    <Style.Triggers><Trigger Property='IsMouseOver' Value='True'><Setter Property='Foreground' Value='{StaticResource Gold}'/></Trigger></Style.Triggers>
  </Style>
  <Style TargetType='CheckBox'>
    <Setter Property='Foreground' Value='{StaticResource Text}'/><Setter Property='FontSize' Value='14'/><Setter Property='Cursor' Value='Hand'/>
    <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='CheckBox'><StackPanel Orientation='Horizontal' Background='Transparent'><Border Width='22' Height='22' CornerRadius='7' Background='#33BFE6FF' BorderBrush='#88BFE6FF' BorderThickness='1'><Path x:Name='M' Data='M4,10 L9,15 L17,5' Stroke='#FFD166' StrokeThickness='3' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round' Opacity='0'/></Border><ContentPresenter Margin='10,0,0,0' VerticalAlignment='Center'/></StackPanel>
      <ControlTemplate.Triggers><Trigger Property='IsChecked' Value='True'><Trigger.EnterActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='M' Storyboard.TargetProperty='Opacity' To='1' Duration='0:0:.18'/></Storyboard></BeginStoryboard></Trigger.EnterActions><Trigger.ExitActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='M' Storyboard.TargetProperty='Opacity' To='0' Duration='0:0:.18'/></Storyboard></BeginStoryboard></Trigger.ExitActions></Trigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter>
  </Style>
</ResourceDictionary>";
    const string Shell = @"
<Grid " + Ns + @" Margin='26' RenderTransformOrigin='.5,.5'>
  <Border CornerRadius='26' Background='#0C1D33'><Border.Effect><DropShadowEffect BlurRadius='26' ShadowDepth='4' Opacity='.55'/></Border.Effect></Border>
  <Grid x:Name='Clip'>
    <Border><Border.Background><LinearGradientBrush StartPoint='0,0' EndPoint='.25,1'><GradientStop Color='#0B1B33' Offset='0'/><GradientStop Color='#123553' Offset='.6'/><GradientStop Color='#1D5C66' Offset='1'/></LinearGradientBrush></Border.Background></Border>
    <Rectangle x:Name='Banner' VerticalAlignment='Top' Height='286'><Rectangle.OpacityMask><LinearGradientBrush StartPoint='0,0' EndPoint='0,1'><GradientStop Color='#FF000000' Offset='.42'/><GradientStop Color='#70000000' Offset='.72'/><GradientStop Color='#00000000' Offset='1'/></LinearGradientBrush></Rectangle.OpacityMask></Rectangle>
    <Path VerticalAlignment='Bottom' Height='40' Stretch='Fill' Fill='#C9DFEA' Opacity='.55' Data='M0,24 C60,4 120,10 190,22 C260,34 320,8 400,14 C480,20 520,34 600,20 C660,10 700,12 740,22 L740,60 L0,60 Z'/>
    <Path VerticalAlignment='Bottom' Height='27' Stretch='Fill' Fill='#F1F8FC' Data='M0,18 C80,34 130,30 210,16 C300,2 350,26 440,24 C520,22 570,4 650,12 C690,16 720,24 740,20 L740,60 L0,60 Z'/>
    <Canvas x:Name='Snow' IsHitTestVisible='False'/>
    <ContentPresenter x:Name='Page'/>
    <Canvas x:Name='Garland' IsHitTestVisible='False' Height='60' VerticalAlignment='Top'/>
    <StackPanel Orientation='Horizontal' HorizontalAlignment='Right' VerticalAlignment='Top' Margin='0,46,18,0'>
      <Button x:Name='Min' Style='{DynamicResource Soft}' Width='36' Height='32' Margin='0,0,8,0' ToolTip=''><Path Data='M0,0 L11,0' Stroke='White' StrokeThickness='2' Margin='-3,0'/></Button>
      <Button x:Name='Quit' Style='{DynamicResource Soft}' Width='36' Height='32'><Path Data='M0,0 L10,10 M10,0 L0,10' Stroke='White' StrokeThickness='2' Margin='-3,0'/></Button></StackPanel>
  </Grid></Grid>";

    readonly Grid root, clip; readonly ContentPresenter page; readonly ScaleTransform zoom = new ScaleTransform(.90, .90); readonly TranslateTransform shift = new TranslateTransform(0, 34); readonly Random rnd = new Random(); bool leaving, bye;
    public bool Locked;                                                          // идёт установка - окно не закрываем

    public static object Parse(string xaml) { return XamlReader.Parse(xaml.Replace("@NS", Ns)); }
    public static BitmapImage Pic(string name) { using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name)) { var b = new BitmapImage(); b.BeginInit(); b.CacheOption = BitmapCacheOption.OnLoad; b.StreamSource = s; b.EndInit(); b.Freeze(); return b; } }

    public Frame(double w, double h) {
        Title = "Winterland"; Width = w + 52; Height = h + 52; WindowStyle = WindowStyle.None; AllowsTransparency = true; Background = Brushes.Transparent; ResizeMode = ResizeMode.CanMinimize; WindowStartupLocation = WindowStartupLocation.CenterScreen; FontFamily = new FontFamily("Segoe UI"); Icon = Pic("logo.png"); UseLayoutRounding = true;
        Resources.MergedDictionaries.Add((ResourceDictionary)Parse(Styles)); root = (Grid)Parse(Shell); Content = root;
        var g = new TransformGroup(); g.Children.Add(zoom); g.Children.Add(shift); root.RenderTransform = g; root.Opacity = 0;
        clip = (Grid)root.FindName("Clip"); page = (ContentPresenter)root.FindName("Page"); clip.Clip = new RectangleGeometry(new Rect(0, 0, w, h), 26, 26); ((Rectangle)root.FindName("Banner")).Fill = new ImageBrush(Pic("banner.jpg")) { Stretch = Stretch.UniformToFill };
        ((Button)root.FindName("Quit")).Click += delegate { Close(); }; ((Button)root.FindName("Min")).Click += delegate { WindowState = WindowState.Minimized; };
        MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { if (e.ButtonState == MouseButtonState.Pressed && e.GetPosition(root).Y < 230) DragMove(); };
        KeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Escape) Close(); };
        Loaded += delegate { MakeGarland(w); MakeSnow(w, h); Enter(); };
        Closing += delegate(object s, System.ComponentModel.CancelEventArgs e) { if (bye) return; e.Cancel = true; if (Locked || leaving) return; leaving = true; Leave(); };
    }
    static DoubleAnimation Anim(double to, double sec, IEasingFunction ease, double delay) { return new DoubleAnimation(to, TimeSpan.FromSeconds(sec)) { EasingFunction = ease, BeginTime = TimeSpan.FromSeconds(delay) }; }
    void Enter() {
        var soft = new CubicEase { EasingMode = EasingMode.EaseOut }; var back = new BackEase { EasingMode = EasingMode.EaseOut, Amplitude = .35 };
        root.BeginAnimation(OpacityProperty, Anim(1, .45, soft, 0)); zoom.BeginAnimation(ScaleTransform.ScaleXProperty, Anim(1, .60, back, 0)); zoom.BeginAnimation(ScaleTransform.ScaleYProperty, Anim(1, .60, back, 0)); shift.BeginAnimation(TranslateTransform.YProperty, Anim(0, .60, soft, 0)); Activate();
    }
    void Leave() {
        var e = new CubicEase { EasingMode = EasingMode.EaseIn }; var o = Anim(0, .28, e, 0); o.Completed += delegate { bye = true; Close(); };
        zoom.BeginAnimation(ScaleTransform.ScaleXProperty, Anim(.93, .28, e, 0)); zoom.BeginAnimation(ScaleTransform.ScaleYProperty, Anim(.93, .28, e, 0)); shift.BeginAnimation(TranslateTransform.YProperty, Anim(26, .28, e, 0)); root.BeginAnimation(OpacityProperty, o);
    }
    /// <summary>Сменить страницу: старая тает, у новой части всплывают одна за другой</summary>
    public void Show(FrameworkElement p) {
        Action put = delegate { page.Content = p; page.BeginAnimation(OpacityProperty, null); page.Opacity = 1; Panel parts = p.FindName("Parts") as Panel; if (parts != null) Reveal(parts, IsLoaded ? 0 : .25); };
        if (page.Content == null) { put(); return; } var a = Anim(0, .22, null, 0); a.Completed += delegate { put(); }; page.BeginAnimation(OpacityProperty, a);
    }
    static void Reveal(Panel p, double wait) {
        int i = 0; foreach (UIElement c in p.Children) { var t = new TranslateTransform(0, 22); c.RenderTransform = t; c.Opacity = 0; double d = wait + .08 * i++; var e = new CubicEase { EasingMode = EasingMode.EaseOut }; c.BeginAnimation(OpacityProperty, Anim(1, .45, e, d)); t.BeginAnimation(TranslateTransform.YProperty, Anim(0, .5, e, d)); }
    }
    /// <summary>Плавно сменить текст</summary>
    public static void Swap(TextBlock t, string s) { if (t.Text == s) return; var a = Anim(0, .15, null, 0); a.Completed += delegate { t.Text = s; t.BeginAnimation(OpacityProperty, Anim(1, .25, null, 0)); }; t.BeginAnimation(OpacityProperty, a); }

    static T Slow<T>(T a) where T : Timeline { a.RepeatBehavior = RepeatBehavior.Forever; Timeline.SetDesiredFrameRate(a, 30); return a; }
    void MakeGarland(double w) {
        var c = (Canvas)root.FindName("Garland"); Color[] cs = { Color.FromRgb(255, 84, 76), Color.FromRgb(255, 209, 102), Color.FromRgb(96, 220, 140), Color.FromRgb(98, 180, 255), Color.FromRgb(255, 130, 205) };
        int n = (int)Math.Round(w / 124); double step = w / n; int k = 0; var fig = new PathFigure { StartPoint = new Point(0, 4) };
        for (int i = 0; i < n; i++) fig.Segments.Add(new QuadraticBezierSegment(new Point((i + .5) * step, 46), new Point((i + 1) * step, 4), true));
        c.Children.Add(new System.Windows.Shapes.Path { Data = new PathGeometry(new[] { fig }), Stroke = new SolidColorBrush(Color.FromRgb(28, 74, 58)), StrokeThickness = 2.4 });
        for (int i = 0; i < n; i++) foreach (double t in new[] { .16, .39, .61, .84 }) {
            double x = (i + t) * step, y = (1 - t) * (1 - t) * 4 + 2 * t * (1 - t) * 46 + t * t * 4; Color q = cs[k % 5];
            var glow = new Ellipse { Width = 46, Height = 46, Fill = new RadialGradientBrush(Color.FromArgb(150, q.R, q.G, q.B), Color.FromArgb(0, q.R, q.G, q.B)) }; Canvas.SetLeft(glow, x - 23); Canvas.SetTop(glow, y - 17); c.Children.Add(glow);
            var cap = new Rectangle { Width = 5, Height = 5, Fill = new SolidColorBrush(Color.FromRgb(28, 74, 58)) }; Canvas.SetLeft(cap, x - 2.5); Canvas.SetTop(cap, y - 1); c.Children.Add(cap);
            var b = new Ellipse { Width = 9.5, Height = 13, Fill = new RadialGradientBrush(Color.FromRgb((byte)(q.R / 3 + 170), (byte)(q.G / 3 + 170), (byte)(q.B / 3 + 170)), q) }; Canvas.SetLeft(b, x - 4.75); Canvas.SetTop(b, y + 2.5); c.Children.Add(b);
            var a = Slow(new DoubleAnimation(1, .25, TimeSpan.FromSeconds(1.1 + .35 * (k % 3))) { AutoReverse = true, EasingFunction = new SineEase { EasingMode = EasingMode.EaseInOut }, BeginTime = TimeSpan.FromSeconds(-.45 * k) }); glow.BeginAnimation(OpacityProperty, a);
            b.BeginAnimation(OpacityProperty, Slow(new DoubleAnimation(1, .6, a.Duration) { AutoReverse = true, EasingFunction = a.EasingFunction, BeginTime = a.BeginTime })); k++;
        }
    }
    void MakeSnow(double w, double h) {
        var c = (Canvas)root.FindName("Snow");
        for (int i = 0; i < 44; i++) {
            double r = 1.4 + rnd.NextDouble() * 2.8, x = rnd.NextDouble() * w, sec = 16 - r * 2.2 + rnd.NextDouble() * 4; var t = new TranslateTransform(); var e = new Ellipse { Width = r * 2, Height = r * 2, Fill = Brushes.White, Opacity = .25 + rnd.NextDouble() * .5, RenderTransform = t }; Canvas.SetLeft(e, x); c.Children.Add(e);
            t.BeginAnimation(TranslateTransform.YProperty, Slow(new DoubleAnimation(-10, h + 10, TimeSpan.FromSeconds(sec)) { BeginTime = TimeSpan.FromSeconds(-rnd.NextDouble() * sec) }));
            t.BeginAnimation(TranslateTransform.XProperty, Slow(new DoubleAnimation(-14, 14, TimeSpan.FromSeconds(2.5 + rnd.NextDouble() * 2.5)) { AutoReverse = true, EasingFunction = new SineEase { EasingMode = EasingMode.EaseInOut }, BeginTime = TimeSpan.FromSeconds(-rnd.NextDouble() * 5) }));
        }
    }
#if RENDER
    public static void Shot(Frame f, string file) {                              // только для проверки вида: кадр окна в файл без показа на экране
        f.WindowStartupLocation = WindowStartupLocation.Manual; f.Left = -5000; f.ShowInTaskbar = false; f.ShowActivated = false;
        var t = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromSeconds(2.2) }; t.Tick += delegate { t.Stop(); var b = new RenderTargetBitmap((int)f.Width, (int)f.Height, 96, 96, PixelFormats.Pbgra32); b.Render(f.root); var e = new PngBitmapEncoder(); e.Frames.Add(BitmapFrame.Create(b)); using (var s = File.Create(file)) e.Save(s); f.bye = true; f.Close(); }; t.Start(); new Application().Run(f);
    }
#endif
}
