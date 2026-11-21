using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Nuttx.CSConfig.Wpf;

internal static class WorkspaceChecks
{
    // A and B must be fresh temporary workspaces. A uses the H723 typed UART profile.
    public static void Run(string a, string b, string captures)
    {
        a = Path.GetFullPath(a);
        b = Path.GetFullPath(b);
        Directory.CreateDirectory(captures);
        string user = Path.Combine(a, "csconfig-user.json");
        string userB = Path.Combine(b, "csconfig-user.json");
        string header = Path.Combine(a, "include", "nuttx", "config.h");
        string uartHeader = Path.Combine(a, "include", "csconfig", "uart-config.h");
        string? originalUartHeader = File.Exists(uartHeader) ? File.ReadAllText(uartHeader) : null;
        string? originalHeader = File.Exists(header) ? File.ReadAllText(header) : null;
        if (File.Exists(user) || File.Exists(userB) || a.Equals(b, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Use two separate scratch workspaces without existing user files.");
        CatalogWindow window = new([]);
        T ui<T>(string name) where T : FrameworkElement => (T)window.FindName(name);
        void pump() => window.Dispatcher.Invoke(DispatcherPriority.ApplicationIdle, () => { });
        void wait(Func<bool> predicate)
        {
            var deadline = DateTime.UtcNow.AddMinutes(2);
            do
            {
                pump();
                if (predicate()) return;
                Thread.Sleep(25);
            } while (DateTime.UtcNow < deadline && !ui<TextBlock>("Status").Text.StartsWith("配置加载失败"));
            throw new Exception(ui<TextBlock>("Status").Text);
        }
        void check(bool ok, string message)
        {
            if (!ok) throw new Exception(message);
            Console.WriteLine(message);
        }
        void snap(string name)
        {
            var visual = (FrameworkElement)window.Content;
            window.UpdateLayout();
            var bitmap = new RenderTargetBitmap((int)visual.ActualWidth, (int)visual.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            bitmap.Render(visual);
            var png = new PngBitmapEncoder();
            png.Frames.Add(BitmapFrame.Create(bitmap));
            using var file = File.Create(Path.Combine(captures, name + ".png"));
            png.Save(file);
        }
        ComboBox uart()
        {
            ui<TextBox>("Search").Text = "OS_UART";
            var tree = ui<TreeView>("Tree");
            var entry = tree.Items.Cast<CatalogEntry>().Single(e => e.Node?.Name == "OS_UART");
            window.UpdateLayout();
            ((TreeViewItem)tree.ItemContainerGenerator.ContainerFromItem(entry)).IsSelected = true;
            return ui<ConfigFields>("Fields").Children.OfType<Panel>().SelectMany(p => p.Children.OfType<ComboBox>())
                .Single(c => AutomationProperties.GetAutomationId(c) == "editor-OS_UART");
        }
        window.Show();
        pump();
        check(ui<StackPanel>("Welcome").IsVisible && ui<TreeView>("Tree").Items.Count == 0 && !ui<Grid>("Editor").IsVisible,
            "Empty startup shows the build-folder chooser and no tree.");
        snap("welcome");
        var welcomeButton = ui<StackPanel>("Welcome").Children.OfType<Button>().Single();
        FileDialogChecks.Choose(welcomeButton, "选择已初始化的 build 目录", a);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(a), "Native folder chooser loaded A.");
        var combo = uart();
        string before = (string)((ComboBoxItem)combo.SelectedItem).Tag;
        string changed = before == "y" ? "n" : "y";
        combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(x => (string)x.Tag == changed);
        window.Activate();
        combo.Focus();
        dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell")!)!;
        shell.SendKeys("^s");
        wait(() => File.Exists(user));
        check((originalHeader == null ? !File.Exists(header) : File.ReadAllText(header) == originalHeader) && (originalUartHeader == null ? !File.Exists(uartHeader) : File.ReadAllText(uartHeader) == originalUartHeader) && !File.Exists(userB),
            "Ctrl+S saved A JSON only. Header and B were untouched.");
        snap("saved-A");
        FileDialogChecks.Choose(ui<Button>("WorkspaceButton"), "选择已初始化的 build 目录", b);
        wait(() => window.IsEnabled && ui<TextBlock>("Status").Text.Contains(b));
        check(!File.Exists(userB), "Switching to B did not transfer A selections.");
        window.Close();
        window = new CatalogWindow(["--build-dir", a]);
        window.Show();
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check((string)((ComboBoxItem)uart().SelectedItem).Tag == changed, "--build-dir A restored the value saved by Ctrl+S.");
        window.Close();
        window = new CatalogWindow(["--build-dir", captures]);
        window.Show();
        wait(() => ui<TextBlock>("Status").Text.StartsWith("配置加载失败"));
        check(ui<TreeView>("Tree").Items.Count == 0 && ui<StackPanel>("Welcome").IsVisible, "Uninitialized folder rejected on clean welcome page.");
        window.Close();
    }
}
