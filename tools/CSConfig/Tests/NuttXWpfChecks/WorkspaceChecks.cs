using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using CSConfig.NuttX;
using CSConfig.Wpf;

internal static class WorkspaceChecks
{
    // A and B must be fresh temporary workspaces. A uses a registered H723 typed UART profile.
    public static void Run(string a, string b, string captures)
    {
        a = Path.GetFullPath(a);
        b = Path.GetFullPath(b);
        captures = Path.GetFullPath(captures);
        Directory.CreateDirectory(captures);
        string user = Path.Combine(a, "product.csconfig");
        string userB = Path.Combine(b, "product.csconfig");
        string header = Path.Combine(a, "include", "nuttx", "config.h");
        string uartHeader = Path.Combine(a, "include", "csconfig", "uart-config.h");
        string? originalUartHeader = File.Exists(uartHeader) ? File.ReadAllText(uartHeader) : null;
        string? originalHeader = File.Exists(header) ? File.ReadAllText(header) : null;
        if (File.Exists(user) || File.Exists(userB) || a.Equals(b, StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Use two separate scratch workspaces without existing user files.");
        var host = new NuttXHostAdapter();
        CatalogWindow window = new([], host: host);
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
        ComboBox exportDtb()
        {
            ui<TextBox>("Search").Text = "SYSTEM_DD";
            var tree = ui<ListBox>("Tree");
            var row = tree.Items.Cast<CatalogRow>().Single(r => r.Node?.Name == "SYSTEM_DD");
            tree.SelectedItem = row;
            window.UpdateLayout();
            return ui<ConfigFields>("Fields").Children.OfType<Panel>().SelectMany(p => p.Children.OfType<ComboBox>())
                .Single(c => AutomationProperties.GetAutomationId(c) == "editor-SYSTEM_DD");
        }
        void setExport(string value)
        {
            var editor = exportDtb();
            editor.SelectedItem = editor.Items.Cast<ComboBoxItem>().Single(x => (string)x.Tag == value);
        }
        void ctrlSave()
        {
            var editor = exportDtb();
            editor.Focus();
            check(System.Windows.Input.ApplicationCommands.Save.InputGestures
                .OfType<System.Windows.Input.KeyGesture>()
                .Any(g => g.Key == System.Windows.Input.Key.S && g.Modifiers == System.Windows.Input.ModifierKeys.Control) &&
                System.Windows.Input.ApplicationCommands.Save.CanExecute(null, editor),
                "Ctrl+S Save gesture is bound and executable from focused editor.");
            System.Windows.Input.ApplicationCommands.Save.Execute(null, editor);
            wait(() => !ui<TextBlock>("Status").Text.Contains("尚未保存"));
        }
        void open(string[] args)
        {
            window.Close();
            window = new CatalogWindow(args, host: host);
            window.Show();
            pump();
        }
        window.Show();
        pump();
        check(ui<StackPanel>("Welcome").IsVisible && ui<ListBox>("Tree").Items.Count == 0 && !ui<Grid>("Editor").IsVisible &&
            ui<Button>("WelcomeOpenButton").IsVisible && ui<Button>("WelcomeOpenButton").Content.ToString()!.Contains("配置文件"),
            "Empty startup offers Open configuration file as its primary action.");
        snap("welcome");
        open(["--workspace", a]);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(a) && !ui<Button>("ExportButton").IsVisible, "--workspace loaded A without ExportButton.");
        window.Close();
        check(!File.Exists(user), "Closing menuconfig without modifications never creates product.csconfig.");
        open(["--workspace", a]);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        var combo = exportDtb();
        string before = (string)((ComboBoxItem)combo.SelectedItem).Tag;
        string changed = before == "y" ? "n" : "y";
        setExport(changed);
        ctrlSave();
        check(File.Exists(user) && !System.Windows.Input.ApplicationCommands.Save.CanExecute(null, window) &&
            System.Windows.Input.ApplicationCommands.SaveAs.CanExecute(null, window),
            "Ctrl+S created product.csconfig in A and disabled redundant Save until modified.");
        string original = File.ReadAllText(user);
        string sibling = Path.Combine(a, "same folder.csconfig");
        string external = Path.Combine(captures, "external folder", "external profile.csconfig");
        Directory.CreateDirectory(Path.GetDirectoryName(external)!);
        var saveAs = ui<Button>("WorkspaceSaveAsButton");
        check(saveAs.IsVisible && saveAs.IsEnabled, "Workspace exposes Save As.");
        FileDialogChecks.Choose(saveAs, "另存配置选择", sibling);
        check(File.ReadAllText(sibling) == original && ui<TextBlock>("Status").Text.Contains(sibling),
            "Same-folder Save As selected the new target.");
        setExport(before);
        ctrlSave();
        string other = File.ReadAllText(sibling);
        check(original != other && File.ReadAllText(user) == original, "Ctrl+S changed the sibling only.");
        FileDialogChecks.Choose(saveAs, "另存配置选择", external);
        check(File.ReadAllText(external) == other, "Save As copied choices to an external path with spaces.");
        setExport(changed);
        string status = ui<TextBlock>("Status").Text;
        FileDialogChecks.Choose(saveAs, "另存配置选择", null);
        check(ui<TextBlock>("Status").Text == status && status.Contains(external) && status.Contains("尚未保存") &&
            File.ReadAllText(external) == other, "Cancel preserved edits, active target and file contents.");
        using (File.Open(external, FileMode.Open, FileAccess.Read, FileShare.Read))
            FileDialogChecks.Choose(ui<Button>("WorkspaceSaveButton"), "保存选择失败", null, messageOnly: true);
        check(ui<TextBlock>("Status").Text == status && File.ReadAllText(external) == other,
            "A locked save target reported failure, retained the pending edit and preserved the file.");
        ctrlSave();
        check(File.ReadAllText(external) == original && File.ReadAllText(sibling) == other && File.ReadAllText(user) == original,
            "After cancel, Ctrl+S changed the external target only.");
        check((originalHeader == null ? !File.Exists(header) : File.ReadAllText(header) == originalHeader) && (originalUartHeader == null ? !File.Exists(uartHeader) : File.ReadAllText(uartHeader) == originalUartHeader) && !File.Exists(userB),
            "Saving preserved both header outputs and B.");
        snap("external-saved");
        open([]);
        FileDialogChecks.Choose(ui<Button>("WelcomeOpenButton"), "打开配置文件", sibling);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(sibling) && (string)((ComboBoxItem)exportDtb().SelectedItem).Tag == before,
            "Welcome button opened the sibling directly without a workspace prompt.");
        wait(() => ui<Button>("WorkspaceButton").IsEnabled);
        check(ui<Button>("WorkspaceButton").IsVisible && ui<Button>("WorkspaceButton").Content.ToString()!.Contains("配置"),
            "Published workspace toolbar exposes Open configuration.");
        FileDialogChecks.Choose(ui<Button>("WorkspaceButton"), "打开配置文件", user);
        wait(() => window.IsEnabled && ui<TextBlock>("Status").Text.Contains(user));
        check((string)((ComboBoxItem)exportDtb().SelectedItem).Tag == changed, "Toolbar opened a second document.");
        snap("toolbar-opened");
        open([sibling]);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(sibling) && (string)((ComboBoxItem)exportDtb().SelectedItem).Tag == before,
            "Positional sibling launch used A and loaded the sibling instead of product.csconfig.");
        open(["--open-file", external]);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(external) && (string)((ComboBoxItem)exportDtb().SelectedItem).Tag == changed,
            "External document opened against matching definitions.");
        setExport(before);
        ctrlSave();
        check(File.ReadAllText(external) == other && File.ReadAllText(user) == original,
            "Reopened external document retained its own save target.");
        string anonymous = Path.Combine(captures, "without-identity.csconfig");
        var snapshot = System.Text.Json.Nodes.JsonNode.Parse(original)!.AsObject();
        snapshot.Remove("project");
        File.WriteAllText(anonymous, snapshot.ToJsonString());
        open(["--open-file", anonymous]);
        wait(() => window.IsEnabled && ui<DockPanel>("SnapshotPanel").IsVisible);
        var grid = ui<DataGrid>("SnapshotGrid");
        check(grid.IsReadOnly && grid.Items.Count > 0 && ui<TextBox>("SnapshotIssue").Text.Contains("项目身份") &&
            !System.Windows.Input.ApplicationCommands.Save.CanExecute(null, window) &&
            !System.Windows.Input.ApplicationCommands.SaveAs.CanExecute(null, window), "Missing identity shows read-only values and no save commands.");
        ui<TextBox>("SnapshotSearch").Text = "CONFIG_SYSTEM_DD";
        check(grid.Items.Count == 1, "Snapshot search finds the saved SYSTEM_DD setting.");
        ui<TextBox>("SnapshotSearch").Text = "NONEXISTENT_SYMBOL_XYZ";
        check(grid.Items.Count == 0, "Snapshot search filters out non-matching symbols.");
        ui<TextBox>("SnapshotSearch").Clear();
        snap("external-readonly-snapshot");
        window.Dispatcher.Invoke(DispatcherPriority.Normal, () => ui<Button>("SnapshotRetryButton").RaiseEvent(new RoutedEventArgs(Button.ClickEvent)));
        wait(() => window.IsEnabled && ui<DockPanel>("SnapshotPanel").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains(anonymous), "Automatic retry preserves the read-only document.");
        open(["--open-file", anonymous, "--workspace", a]);
        wait(() => ui<TextBlock>("Status").Text.StartsWith("用法"));
        check(!ui<Grid>("Editor").IsVisible, "A command-line workspace override cannot bind an existing file.");
        open([]);
        FileDialogChecks.Choose(ui<Button>("NewProjectButton"), "选择已初始化的 build 目录", a);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check(ui<TextBlock>("Status").Text.Contains("尚未命名") && (string)((ComboBoxItem)exportDtb().SelectedItem).Tag == before,
            "New document used the project baseline even when product.csconfig contained an override.");
        setExport(changed);
        string fresh = Path.Combine(captures, "new project profile.csconfig");
        FileDialogChecks.Choose(ui<Button>("WorkspaceSaveButton"), "另存配置选择", fresh);
        check(File.ReadAllText(fresh) == original && File.ReadAllText(user) == original && ui<TextBlock>("Status").Text.Contains(fresh),
            "Saving a new document prompted for its name and preserved the project default.");
        open(["--workspace", a]);
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        check((string)((ComboBoxItem)exportDtb().SelectedItem).Tag == changed &&
            !System.Windows.Input.ApplicationCommands.Save.CanExecute(null, window),
            "--workspace A restored the value saved by Ctrl+S with Save disabled while clean.");
        open(["--workspace", captures]);
        wait(() => ui<TextBlock>("Status").Text.StartsWith("配置加载失败"));
        check(ui<ListBox>("Tree").Items.Count == 0 && ui<StackPanel>("Welcome").IsVisible, "Uninitialized folder rejected on clean welcome page.");
        string old = Path.Combine(a, "legacy.json");
        File.WriteAllText(old, original);
        open([old]);
        wait(() => window.IsEnabled && ui<StackPanel>("Welcome").IsVisible && ui<TextBlock>("Status").Text.Contains(".csconfig"));
        check(!ui<Grid>("Editor").IsVisible && File.ReadAllText(old) == original, "Rejected old .json at the document entry point.");
        string damaged = Path.Combine(a, "damaged.csconfig");
        File.WriteAllText(damaged, "{");
        open([damaged]);
        wait(() => ui<TextBlock>("Status").Text.StartsWith("配置加载失败"));
        check(!ui<Grid>("Editor").IsVisible && File.ReadAllText(damaged) == "{" && File.ReadAllText(user) == original,
            "Malformed selection document left the original and workspace default intact.");
        window.Close();
    }
}
