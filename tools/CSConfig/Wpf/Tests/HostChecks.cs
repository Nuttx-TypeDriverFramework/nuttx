using System.IO;
using System.Reflection;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Automation;
using System.Windows.Input;
using System.Windows.Documents;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using CSConfig.Runtime;
using Nuttx.CSConfig.Wpf;

internal static class HostChecks
{
    [STAThread]
    public static int Main(string[] args)
    {
        _ = new Application { ShutdownMode = ShutdownMode.OnExplicitShutdown };
        SynchronizationContext.SetSynchronizationContext(new DispatcherSynchronizationContext());
        if (args is ["--workspace-check", var a, var b, var captures])
        {
            WorkspaceChecks.Run(a, b, captures);
            return 0;
        }
        if (args is ["--menu-layout", var build, var pictures])
        {
            Directory.CreateDirectory(pictures);
            Run(false, pictures, workspace: Path.GetFullPath(build), layoutOnly: true);
            return 0;
        }
        if (args is ["--runtime-workspace", var directory, var images])
        {
            Directory.CreateDirectory(images);
            Run(false, images, workspace: Path.GetFullPath(directory));
            return 0;
        }
        if (args is ["--standalone"])
        {
            Run(false, null, standalone: true);
            return 0;
        }
        string? screenshots = args.Length == 1 ? Path.GetFullPath(args[0]) : null;
        if (screenshots != null) Directory.CreateDirectory(screenshots);
        Run(false, screenshots);
        Run(true, screenshots);
        return 0;
    }

    static void Run(bool example, string? screenshots, bool standalone = false, string? workspace = null, bool layoutOnly = false)
    {
        if (!layoutOnly && workspace != null && File.Exists(Path.Combine(workspace, "csconfig-user.json")))
            throw new ArgumentException("Choose a scratch workspace without user selections.");
        var window = workspace == null ? new CatalogWindow([], demo: true) : new CatalogWindow(["--build-dir", workspace]);
        window.Show();
        T ui<T>(string name) where T : FrameworkElement => (T)window.FindName(name);
        var tree = ui<TreeView>("Tree");
        var search = ui<TextBox>("Search");
        T field<T>(string name) where T : FrameworkElement
        {
            var panels = ui<ConfigFields>("Fields").Children.OfType<Panel>();
            return panels.SelectMany(p => p.Children.OfType<T>()).Single(x => AutomationProperties.GetAutomationId(x) == name);
        }
        Action<string>? focusItem = null;
        void pick(string name, string value)
        {
            focusItem?.Invoke(name);
            var combo = field<ComboBox>("editor-" + name);
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == value);
        }
        void type(string name, string text)
        {
            focusItem?.Invoke(name);
            var box = field<TextBox>("editor-" + name);
            box.BringIntoView();
            window.Activate();
            Keyboard.Focus(box);
            box.SelectAll();
            if (text.Length == 0) EditingCommands.Backspace.Execute(null, box);
            else foreach (char ch in text)
                TextCompositionManager.StartComposition(new TextComposition(InputManager.Current, box, ch.ToString()));
            if (!box.IsKeyboardFocused || box.Text != text || box.CaretIndex != text.Length)
                throw new Exception($"Lost edit or caret for {name}: expected {text}, actual {box.Text}/{box.CaretIndex}");
        }
        var source = ui<Expander>("SourcePanel");
        var status = ui<TextBlock>("Status");
        void pump() => window.Dispatcher.Invoke(DispatcherPriority.ApplicationIdle, () => { });
        void wait(Func<bool> done)
        {
            DateTime deadline = DateTime.UtcNow.AddSeconds(90);
            while (!done())
            {
                pump();
                if (DateTime.UtcNow > deadline) throw new TimeoutException(status.Text);
                Thread.Sleep(25);
            }
        }
        void click(Button button) => button.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        void check(bool passed, string message)
        {
            if (!passed) throw new InvalidOperationException(message);
            Console.WriteLine(message);
        }
        ConfigNode select(string query, Func<ConfigNode, bool>? match = null)
        {
            search.Text = query;
            bool matches(CatalogEntry e) => e.Node is { } n && (match?.Invoke(n) ?? n.Name == query);
            wait(() => tree.Items.Cast<CatalogEntry>().Any(matches) &&
                tree.Items.Cast<CatalogEntry>().All(e => e.Matches(query)));
            var entry = tree.Items.Cast<CatalogEntry>().First(matches);
            window.UpdateLayout();
            ((TreeViewItem)tree.ItemContainerGenerator.ContainerFromItem(entry)).IsSelected = true;
            return entry.Node!;
        }
        void snap(string name, ComboBox? open = null)
        {
            if (screenshots is null) return;
            var scroll = tree.Template.FindName("_tv_scrollviewer_", tree) as ScrollViewer;
            scroll?.ScrollToLeftEnd();
            window.UpdateLayout();
            pump();
            var visual = (FrameworkElement)window.Content;
            var bitmap = new RenderTargetBitmap((int)visual.ActualWidth, (int)visual.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            bitmap.Render(visual);
            if (open != null)
            {
                var popup = (Popup)open.Template.FindName("PART_Popup", open);
                var child = (FrameworkElement)popup.Child;
                var origin = visual.PointFromScreen(child.PointToScreen(new Point()));
                var overlay = new DrawingVisual();
                using (var draw = overlay.RenderOpen())
                    draw.DrawRectangle(new VisualBrush(child), null, new Rect(origin, child.RenderSize));
                bitmap.Render(overlay);
            }
            var png = new PngBitmapEncoder();
            png.Frames.Add(BitmapFrame.Create(bitmap));
            using var file = File.Create(Path.Combine(screenshots, name + ".png"));
            png.Save(file);
        }
        void sourceLines(ConfigNode node, string original, string converted)
        {
            bool marked(string name, string expected) => ui<TextBox>(name).Text.Split('\n')
                .Any(l => l.StartsWith('›') && l.Contains(expected, StringComparison.Ordinal));
            source.IsExpanded = true;
            ui<TabItem>("OriginalTab").IsSelected = true;
            check(marked("Original", original), $"{ui<TextBlock>("OriginalPath").Text} → {original}");
            ui<TabItem>("ConvertedTab").IsSelected = true;
            check(node.CsLine > 0 && marked("Converted", converted), $"{node.Source}:{node.CsLine} → {converted}");
        }
        void exported(params string[] expected)
        {
            // Read the same instance edited by the controls, bypassing only the native save dialog.
            var model = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
            string header = Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".h");
            try
            {
                model.Session.ExportEffective(header);
                var lines = File.ReadAllLines(header);
                foreach (var line in expected) check(lines.Contains(line), line);
            }
            finally { File.Delete(header); }
        }
        wait(() => ui<Button>("ExportButton").IsEnabled);
        if (layoutOnly)
        {
            TreeViewItem branch(ItemsControl owner, string prompt)
            {
                window.UpdateLayout();
                var entry = owner.Items.Cast<CatalogEntry>().Single(item => item.Node?.Prompt == prompt);
                var item = (TreeViewItem)owner.ItemContainerGenerator.ContainerFromItem(entry);
                item.BringIntoView();
                item.IsSelected = true;
                item.IsExpanded = true;
                window.UpdateLayout();
                return item;
            }
            ComboBox currentChoice() => ui<ConfigFields>("Fields").Children.OfType<Panel>().Single().Children.OfType<ComboBox>().Single();
            void open(ComboBox combo)
            {
                combo.IsDropDownOpen = true;
                pump(); window.UpdateLayout();
                Thread.Sleep(200); pump();
            }
            var license = branch(tree, "License Setup");
            check(license.Items.Count >= 6 && ui<ConfigFields>("Fields").Children.Count == 0 && !source.IsExpanded, "License Setup shows its description and no editors.");
            snap("01-license-menu");
            branch(license, "Use components that have BSD licenses");
            check(ui<ConfigFields>("Fields").Children.Count == 1 && field<ComboBox>("editor-ALLOW_BSD_COMPONENTS").IsVisible, "Selecting the BSD item shows one editor.");
            snap("02-single-config");
            var setup = branch(tree, "Build Setup");
            var host = branch(setup, "Build Host Platform");
            var combo = currentChoice();
            var options = combo.Items.Cast<ComboBoxItem>().ToArray();
            check(options.Select(o => (string)o.Content).SequenceEqual(["Linux","macOS","Windows","Other"]), "Build Host Platform offers Linux, macOS, Windows, Other.");
            check(!host.Items.Cast<CatalogEntry>().Any(e => options.Any(o => (string)o.Tag == e.Node?.Name)), "The host tree contains no duplicate candidate fields.");
            open(combo); snap("03-host-options", combo); combo.IsDropDownOpen = false;
            string saved = (string)((ComboBoxItem)combo.SelectedItem).Tag;
            combo.SelectedItem = options.Single(o => (string)o.Tag == "HOST_WINDOWS");
            window.UpdateLayout(); pump();
            var environment = host.Items.Cast<CatalogEntry>().Single(e => e.Node?.Prompt == "Windows Build Environment");
            check(environment.Node!.Visible, "Windows Build Environment appears beneath the host choice.");
            branch(host, "Windows Build Environment");
            check(currentChoice().Items.Count > 0, "The Windows-specific choice is editable.");
            snap("04-windows-subtree");
            host.IsSelected = true;
            combo = currentChoice();
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == "HOST_LINUX");
            window.UpdateLayout(); pump();
            check(!host.Items.Cast<CatalogEntry>().Any(e => e.Node?.Prompt == "Windows Build Environment"), "Linux removes the Windows-specific subtree.");
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == saved);
            setup.IsExpanded = false;
            license.IsExpanded = false;
            var system = branch(tree, "System Type");
            var cpuItem = branch(system, "CPU Architecture");
            var cpu = ((CatalogEntry)cpuItem.Header).Node!;
            combo = currentChoice();
            check(cpu.IsValueChoice && cpu.Options.Any(o => o.Name == "ARCH_ARM") && cpu.Options.Any(o => o.Name == "ARCH_SIM"), "CPU Architecture exposes one typed selection with ARM and Simulation candidates.");
            open(combo); snap("05-cpu-options", combo); combo.IsDropDownOpen = false;
            search.Text = "CONFIG_ARCH_ARM64"; window.UpdateLayout();
            var hit = tree.Items.Cast<CatalogEntry>().Single(e => e.Node == cpu);
            ((TreeViewItem)tree.ItemContainerGenerator.ContainerFromItem(hit)).IsSelected = true;
            source.IsExpanded = true;
            check(ui<TextBox>("Converted").Text.Split('\n').Any(line => line.StartsWith('›') && line.Contains("ARCH_ARM64")), "A candidate macro search opens its choice and highlights its author declaration.");
            snap("06-cpu-source");
            window.Hide();
            return;
        }
        if (workspace != null)
        {
            var uniqueId = select("GET_UNIQUEID");
            check(uniqueId.SessionKey.Length > 0 && uniqueId.Editable, "Converted kernel field is editable in the selected workspace.");
            pick("GET_UNIQUEID", "y");
            check(uniqueId.Value == "y" && ui<TextBlock>("State").Text.Contains("有效值  y"), "The session effective value appears immediately.");
            check(ui<TextBlock>("RuntimeUpdate").Text.Contains("最近一次会话求值"), "The window shows the latest runtime update.");
            snap("kernel-runtime");
            select("Motor control drivers", n => n.Name == "MOTOR");
            pick("MOTOR", "y");
            select("FOC (Field Oriented Controller) driver support", n => n.Name == "MOTOR_FOC");
            pick("MOTOR_FOC", "y");
            select("INDUSTRY_FOC");
            pick("INDUSTRY_FOC", "y");
            check(select("LIBDSP").Value == "y" && select("LIBDSP_PRECISION").Editable, "Industry FOC activates the DSP library and makes its precision editable.");
            select("INDUSTRY_FOC");
            pick("INDUSTRY_FOC", "n");
            check(select("LIBDSP").Value == "n", "Removing the FOC requirement releases the DSP library.");
            select("AUDIOUTILS_LAME");
            pick("AUDIOUTILS_LAME", "y");
            ApplicationCommands.Save.Execute(null, window);
            string userFile = Path.Combine(workspace, "csconfig-user.json");
            check(File.Exists(userFile), "Saved kernel and apps choices to the active workspace.");
            string preview = Path.Combine(Path.GetFullPath(screenshots!), "edited.h");
            if (File.Exists(preview)) throw new IOException("Choose an empty screenshot directory.");
            FileDialogChecks.Choose(ui<Button>("ExportButton"), "导出当前求值结果", preview);
            var lines = File.ReadAllLines(preview);
            check(lines.Contains("#define CONFIG_GET_UNIQUEID 1") && lines.Contains("#define CONFIG_AUDIOUTILS_LAME 1"),
                "WPF exported kernel and apps choices into the same header.");
            window.Close();
            window = new CatalogWindow(["--build-dir", workspace]);
            window.Show();
            tree = ui<TreeView>("Tree");
            search = ui<TextBox>("Search");
            wait(() => ui<Button>("ExportButton").IsEnabled);
            check(select("GET_UNIQUEID").Value == "y" && select("AUDIOUTILS_LAME").Value == "y",
                "Reopening the workspace restored both choices.");
            snap("apps-reopened");
            window.Close();
            return;
        }
        if (standalone)
        {
            var node = select("LIBDSP");
            check(node.Source == "nuttx/libs/libdsp/CSConfig.cs" && node.Line == 0, "Compiled C# module loaded without original locations");
            window.UpdateLayout(); pump();
            source.IsExpanded = true;
            check(!ui<TabItem>("OriginalTab").IsEnabled && ui<Button>("LocateSource").IsVisible, $"Source directory optional: migration={ui<TabItem>("OriginalTab").IsEnabled}, locate={ui<Button>("LocateSource").Visibility}, source={ui<TextBox>("Converted").Text}");
            pick("LIBDSP", "y");
            exported("#define CONFIG_LIBDSP 1");
        }
        else if (example)
        {
            click(ui<Button>("ExampleButton"));
            wait(() => window.IsEnabled && !ui<Button>("BaselineButton").IsEnabled);
            var menuEntry = tree.Items.Cast<CatalogEntry>().Single(x => x.Node?.Prompt == "Arithmetic example");
            window.UpdateLayout();
            var branch = (TreeViewItem)tree.ItemContainerGenerator.ContainerFromItem(menuEntry);
            branch.IsExpanded = true;
            branch.IsSelected = true;
            window.UpdateLayout();
            bool treeVisible(string name)
            {
                var child = menuEntry.Children.Single(n => n.Node?.Name == name);
                return branch.ItemContainerGenerator.ContainerFromItem(child) is TreeViewItem item && item.IsVisible;
            }
            var menu = menuEntry.Node!;
            var first = menu.Children.Single(n => n.Name == "SUM_FIRST");
            var result = menu.Children.Single(n => n.Name == "SUM_RESULT");
            var second = menu.Children.Single(n => n.Name == "SUM_SECOND");
            source.IsExpanded = false;
            check(ui<ConfigFields>("Fields").Children.Count == 0, "An ordinary menu shows no child editors.");
            focusItem = name =>
            {
                var entry = menuEntry.Children.Single(n => n.Node?.Name == name);
                ((TreeViewItem)branch.ItemContainerGenerator.ContainerFromItem(entry)).IsSelected = true;
                window.UpdateLayout();
            };
            focusItem("SUM_RESULT");
            check(!result.Editable && field<TextBlock>("value-SUM_RESULT").Text == "5", "Default sum is read-only and equals 5");
            type("SUM_FIRST", "");
            check(first.Value == "2" && result.Value == "5", "Empty transient input preserves last valid result and focus");
            type("SUM_FIRST", "-");
            check(first.Value == "2", "Lone sign preserves last valid number and caret");
            type("SUM_FIRST", "-1");
            check(first.Value == "2" && status.Text.Contains("non-negative", StringComparison.OrdinalIgnoreCase), status.Text);
            click(ui<Button>("ExportButton"));
            exported("#define CONFIG_SUM_FIRST 2", "#define CONFIG_SUM_RESULT 5");
            snap("wpf-sidecar-constraint");
            type("SUM_FIRST", "1");
            check(second.Value == "2" && result.Value == "3", "First field focused: 1 + computed default 2 = 3");
            type("SUM_SECOND", "-");
            check(!ui<ConfigFields>("Fields").Valid && status.Text.Contains("SUM_SECOND"), "Invalid current input blocks saving.");
            type("SUM_SECOND", "2");
            check(result.Value == "3" && ui<ConfigFields>("Fields").Valid, "Second field focused: 1 + 2 = 3, no Enter or blur");
            snap("wpf-sidecar-live");
            type("SUM_FIRST", "19");
            check(first.Value == "19" && second.Value == "2" && result.Value == "21", "Two successive keystrokes retain focus, caret and explicit second input");
            type("SUM_FIRST", "7"); type("SUM_SECOND", "8");
            focusItem("SUM_RESULT");
            check(field<TextBlock>("value-SUM_RESULT").Text == "15", "Edited sum is 15");
            snap("wpf-sidecar-computed");
            exported("#define CONFIG_SUM_FIRST 7", "#define CONFIG_SUM_SECOND 8", "#define CONFIG_SUM_RESULT 15");
            pick("ARITHMETIC_OPERATION", "SUM_SUBTRACT");
            check(result.Value == "-1", "Subtract choice recomputes 7 - 8 = -1");
            pick("SUM_ENABLED", "n");
            window.UpdateLayout();
            check(!treeVisible("SUM_ACTIVE_DETAIL") && treeVisible("SUM_IDLE_DETAIL"), "Tree hides the active branch and displays the else branch");
            pick("SUM_ENABLED", "y");
            window.UpdateLayout();
            check(treeVisible("SUM_ACTIVE_DETAIL") && !treeVisible("SUM_IDLE_DETAIL"), "Tree restores the active branch and hides the else branch");
            pick("SUM_ENABLED", "n");
            var scratch = Directory.CreateTempSubdirectory("csconfig-wpf-");
            try
            {
                string saved = Path.Combine(scratch.FullName, "saved.json");
                string old = Path.Combine(scratch.FullName, "older.json");
                string updated = Path.Combine(scratch.FullName, "updated.json");
                var open = ui<MenuItem>("OpenChoicesButton");
                var save = ui<MenuItem>("SaveChoicesButton");
                FileDialogChecks.Choose(save, "另存配置选择", saved);
                check(File.Exists(saved), "Native Save As dialog wrote selections");
                const string previous = """
                    {"formatVersion":1,"selections":{
                      "SUM_FIRST":{"value":"6","type":"int"},
                      "SUM_REMOVED_INPUT":{"value":"27","type":"int"},
                      "SUM_OLD_OPERATION":{"value":"y","type":"bool","choice":"ARITHMETIC_OPERATION"}}}
                    """;
                File.WriteAllText(old, previous);
                FileDialogChecks.Choose(open, "打开配置选择", old);
                var messages = ui<TextBox>("RestoreMessages").Text;
                check(messages.Contains("SUM_REMOVED_INPUT") && messages.Contains("SUM_OLD_OPERATION"), messages);
                check(first.Value == "6" && result.Visible && result.Value == "13", "Restored first=6, deleted choice member uses current Add default");
                snap("wpf-sidecar-restore");
                type("SUM_FIRST", "12");
                FileDialogChecks.Choose(save, "另存配置选择", updated);
                check(File.Exists(updated) && File.ReadAllText(old) == previous, "Edited compatible profile saved separately, original unchanged");
                FileDialogChecks.Choose(open, "打开配置选择", saved);
                check(first.Value == "7" && !result.Visible, "Native Open dialog restored saved inputs and choice");
                FileDialogChecks.Choose(open, "打开配置选择", updated);
                check(first.Value == "12" && result.Value == "25" && !ui<Expander>("RestorePanel").IsVisible, "Compatible resave reopens cleanly");
                string cliFile = Path.Combine(scratch.FullName, "cli.json");
                string edit = Path.Combine(scratch.FullName, "edits.json");
                File.WriteAllText(edit, """{"SUM_FIRST":"4"}""");
                var command = new System.Diagnostics.ProcessStartInfo("dotnet") { UseShellExecute = false };
                foreach (var arg in new[] { typeof(ConvertedConfig).Assembly.Location, "--authoring-example",
                    Path.Combine(scratch.FullName, "cli.h"), edit, "--load-user", updated, "--save-user", cliFile })
                    command.ArgumentList.Add(arg);
                using var cli = System.Diagnostics.Process.Start(command)!;
                cli.WaitForExit();
                check(cli.ExitCode == 0, "CLI loaded WPF choices, edited and saved a new v1 file");
                FileDialogChecks.Choose(open, "打开配置选择", cliFile);
                check(first.Value == "4" && second.Value == "5" && result.Value == "9", "WPF opened genuine CLI v1 and recomputed 4 + 5 = 9");
            }
            finally { scratch.Delete(true); }
        }
        else
        {
            Console.WriteLine(ui<TextBlock>("Count").Text);
            var setup = tree.Items.Cast<CatalogEntry>().Single(x => x.Node?.Prompt == "Build Setup");
            window.UpdateLayout();
            var branch = (TreeViewItem)tree.ItemContainerGenerator.ContainerFromItem(setup);
            branch.IsExpanded = true;
            branch.IsSelected = true;
            source.IsExpanded = true;
            check(setup.Children.Count > 0, "Real Build Setup menu");
            sourceLines(setup.Node!, "menu \"Build Setup\"", ".Menu(\"Build Setup\"");
            snap("wpf-sidecar-menu");
            var all = ui<CheckBox>("ShowHidden");
            all.IsChecked = true;
            all.RaiseEvent(new RoutedEventArgs(CheckBox.ClickEvent));
            var precision = select("LIBDSP_PRECISION");
            check(!precision.Editable && ui<TextBlock>("State").Text.Contains("Libdsp", StringComparison.OrdinalIgnoreCase), "LibDSP dependency: " + ui<TextBlock>("State").Text);
            select("LIBDSP");
            pick("LIBDSP", "y");
            select("LIBDSP_PRECISION");
            type("LIBDSP_PRECISION", "2");
            source.IsExpanded = true;
            check(precision.Value == "2" && ui<TextBox>("Converted").Text.Contains("Config<int>"), "Real typed LibDSP declaration");
            sourceLines(precision, "config LIBDSP_PRECISION", "Config<int>(\"LIBDSP_PRECISION\"");
            snap("wpf-sidecar-edit");
            foreach (var (name, file) in new[] { ("STM32_USART1_HAVE_RXDMA", "CSConfig.uart.cs"), ("UART0_SERIALDRIVER", "CSConfig-uart.cs") })
            {
                var node = select(name);
                check((string)ui<TabItem>("ConvertedTab").Header == file, name + " -> " + file);
                sourceLines(node, "config " + name, $"Config<bool>(\"{name}\"");
            }
            var hostChoice = select("Build Host Platform", n => n.Kind == "choice");
            var options = field<ComboBox>("editor-Build Host Platform");
            var choices = options.Items.Cast<ComboBoxItem>().ToArray();
            var mac = choices.Single(c => (string)c.Tag == "HOST_MACOS");
            options.SelectedItem = mac;
            check(hostChoice.Options.Single(c => c.Name == "HOST_MACOS").Value == "y" && hostChoice.Options.Count(c => c.Value == "y") == 1, "Build Host Platform selects macOS exclusively");
            sourceLines(hostChoice, "choice", ".Choice<HostPlatform>(");
            snap("wpf-sidecar-choice");
            exported("#define CONFIG_HOST_MACOS 1", "#define CONFIG_LIBDSP_PRECISION 2");
        }
        window.Hide();
    }
}
