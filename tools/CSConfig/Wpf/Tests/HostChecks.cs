using System.IO;
using System.Reflection;
using System.Text.Json;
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
            VerifyCycleUi();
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
        if (!layoutOnly && workspace != null && File.Exists(Path.Combine(workspace, "product.csconfig")))
            throw new ArgumentException("Choose a scratch workspace without user selections.");
        var window = workspace == null ? new CatalogWindow([], demo: true) : new CatalogWindow(["--workspace", workspace]);
        if (!standalone && workspace == null && File.Exists(Path.Combine(Directory.GetCurrentDirectory(), "nuttx", "CSConfig.cs")))
            typeof(CatalogWindow).GetField("customerRoot", BindingFlags.Instance | BindingFlags.NonPublic)!
                .SetValue(window, Directory.GetCurrentDirectory());
        window.Show();
        T ui<T>(string name) where T : FrameworkElement => (T)window.FindName(name);
        var tree = ui<ListBox>("Tree");
        var search = ui<TextBox>("Search");
        static IEnumerable<T> VisualDescendants<T>(DependencyObject root) where T : DependencyObject
        {
            int count = VisualTreeHelper.GetChildrenCount(root);
            for (int i = 0; i < count; i++)
            {
                var child = VisualTreeHelper.GetChild(root, i);
                if (child is T match) yield return match;
                foreach (var nested in VisualDescendants<T>(child))
                    yield return nested;
            }
        }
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
            bool matches(CatalogRow r) => r.Node is { } n && (match?.Invoke(n) ?? n.Name == query);
            wait(() => tree.Items.Cast<CatalogRow>().Any(matches) &&
                tree.Items.Cast<CatalogRow>().All(r => r.Entry.Matches(query)));
            var row = tree.Items.Cast<CatalogRow>().First(matches);
            tree.SelectedItem = row;
            window.UpdateLayout();
            return row.Node!;
        }
        void snap(string name, ComboBox? open = null)
        {
            if (screenshots is null) return;
            var scroll = VisualDescendants<ScrollViewer>(tree).FirstOrDefault();
            scroll?.ScrollToLeftEnd();
            window.UpdateLayout();
            pump();
            var visual = (FrameworkElement)window.Content;
            var bitmap = new RenderTargetBitmap((int)visual.ActualWidth, (int)visual.ActualHeight, 96, 96, PixelFormats.Pbgra32);
            bitmap.Render(visual);
            if (open != null && open.Template.FindName("PART_Popup", open) is Popup { IsOpen: true, Child: FrameworkElement child })
            {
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
        wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
        if (layoutOnly)
        {
            CatalogEntry branch(CatalogEntry? owner, string prompt)
            {
                window.UpdateLayout();
                var row = window.VisibleRows.Single(r =>
                    (owner == null ? r.ParentRow == null : ReferenceEquals(r.ParentRow?.Entry, owner)) &&
                    r.Node?.Prompt == prompt);
                window.SetExpanded(row.Entry, true);
                var refreshed = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, row.Entry));
                tree.SelectedItem = refreshed;
                tree.ScrollIntoView(refreshed);
                window.UpdateLayout();
                return refreshed.Entry;
            }
            CatalogRow[] childrenOf(CatalogEntry owner) =>
                window.VisibleRows.Where(r => ReferenceEquals(r.ParentRow?.Entry, owner)).ToArray();
            ComboBox currentChoice() => ui<ConfigFields>("Fields").Children.OfType<Panel>().Single().Children.OfType<ComboBox>().Single();
            void open(ComboBox combo)
            {
                combo.IsDropDownOpen = true;
                pump(); window.UpdateLayout();
                Thread.Sleep(200); pump();
            }
            var license = branch(null, "License Setup");
            check(childrenOf(license).Length >= 6 && ui<ConfigFields>("Fields").Children.Count == 0 && !source.IsExpanded, "License Setup shows its description and no editors.");
            snap("01-license-menu");
            branch(license, "Use components that have BSD licenses");
            check(ui<ConfigFields>("Fields").Children.Count == 1 && field<ComboBox>("editor-ALLOW_BSD_COMPONENTS").IsVisible, "Selecting the BSD item shows one editor.");
            snap("02-single-config");
            var setup = branch(null, "Build Setup");
            var host = branch(setup, "Build Host Platform");
            var combo = currentChoice();
            var options = combo.Items.Cast<ComboBoxItem>().ToArray();
            check(options.Select(o => (string)o.Content).SequenceEqual(["Linux","macOS","Windows","Other"]), "Build Host Platform offers Linux, macOS, Windows, Other.");
            check(!childrenOf(host).Any(r => options.Any(o => (string)o.Tag == r.Node?.Name)), "The host tree contains no duplicate candidate fields.");
            open(combo); snap("03-host-options", combo); combo.IsDropDownOpen = false;
            string saved = (string)((ComboBoxItem)combo.SelectedItem).Tag;
            combo.SelectedItem = options.Single(o => (string)o.Tag == "HOST_WINDOWS");
            window.UpdateLayout(); pump();
            var environment = childrenOf(host).Single(r => r.Node?.Prompt == "Windows Build Environment");
            check(environment.Node!.Visible, "Windows Build Environment appears beneath the host choice.");
            branch(host, "Windows Build Environment");
            check(currentChoice().Items.Count > 0, "The Windows-specific choice is editable.");
            snap("04-windows-subtree");
            tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, host));
            window.UpdateLayout();
            combo = currentChoice();
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == "HOST_LINUX");
            window.UpdateLayout(); pump();
            check(!childrenOf(host).Any(r => r.Node?.Prompt == "Windows Build Environment"), "Linux removes the Windows-specific subtree.");
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == saved);
            window.SetExpanded(setup, false);
            window.SetExpanded(license, false);
            var system = branch(null, "System Type");
            var cpuEntry = branch(system, "CPU Architecture");
            var cpu = cpuEntry.Node!;
            combo = currentChoice();
            check(cpu.IsValueChoice && cpu.Options.Any(o => o.Name == "ARCH_ARM") && cpu.Options.Any(o => o.Name == "ARCH_SIM"), "CPU Architecture exposes one typed selection with ARM and Simulation candidates.");
            open(combo); snap("05-cpu-options", combo); combo.IsDropDownOpen = false;
            search.Text = "CONFIG_ARCH_ARM64"; window.UpdateLayout();
            var hit = tree.Items.Cast<CatalogRow>().Single(r => r.Node == cpu);
            tree.SelectedItem = hit;
            window.UpdateLayout();
            source.IsExpanded = true;
            check(ui<TextBox>("Converted").Text.Split('\n').Any(line => line.StartsWith('›') && line.Contains("ARCH_ARM64")), "A candidate macro search opens its choice and highlights its author declaration.");
            snap("06-cpu-source");
            window.Hide();
            return;
        }
        if (workspace != null)
        {
            string userFile = Path.Combine(workspace, "product.csconfig");
            string captures = Path.GetFullPath(screenshots!);
            void reopen(string file)
            {
                window.Close();
                window = new CatalogWindow([file]);
                window.Show();
                tree = ui<ListBox>("Tree");
                search = ui<TextBox>("Search");
                wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
            }
            void compareSnapshot(string saved, string stage)
            {
                var live = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
                string reference = Path.Combine(captures, stage + ".config");
                live.ExportHeader(Path.Combine(captures, stage + ".h"), reference);
                var expected = File.ReadAllLines(reference);
                using var doc = JsonDocument.Parse(File.ReadAllText(saved));
                var body = doc.RootElement.GetProperty("symbols");
                foreach (var line in expected)
                {
                    var pair = line.StartsWith("# CONFIG_") ? new[] { line[2..^11], "n" } : line.Split('=', 2);
                    string value = pair[1];
                    if (value.StartsWith('"')) value = System.Text.RegularExpressions.Regex.Replace(value[1..^1], @"\\(.)", "$1");
                    if (body.GetProperty(pair[0]).GetProperty("effectiveValue").GetString() != value)
                        throw new InvalidDataException($"{stage}: {pair[0]} differs from {reference}.");
                }
                check(expected.Length > 100 && body.EnumerateObject().Count(p => p.Value.GetProperty("emitted").GetBoolean()) == expected.Length,
                    $"{stage}: all {expected.Length} effective settings match the workspace .config.");
            }
            check(!ui<Button>("ExportButton").IsVisible,
                "Workspace menuconfig hides ExportButton so editing focuses purely on .csconfig intent.");
            ApplicationCommands.Save.Execute(null, window);
            check(!ApplicationCommands.Save.CanExecute(null, window) && ApplicationCommands.SaveAs.CanExecute(null, window),
                "Unmodified existing .csconfig disables Save while keeping Save As enabled.");
            compareSnapshot(userFile, "baseline");
            File.Copy(userFile, Path.Combine(captures, "baseline.csconfig"));
            var liveBaseline = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
            if (liveBaseline.Find("ARCH_ARM").Value == "y")
            {
                select("ARCH_USE_MPU");
                check(ui<TextBlock>("State").Text.Contains("只读 · 因已启用 MPU support (CONFIG_ARM_MPU) 而自动选中", StringComparison.Ordinal) &&
                    ui<WrapPanel>("SelectorLinks").IsVisible,
                    "ARCH_USE_MPU displays causal provenance from ARM_MPU: " + ui<TextBlock>("State").Text);
                var jumpMpu = ui<WrapPanel>("SelectorLinks").Children.OfType<Button>()
                    .Single(b => AutomationProperties.GetAutomationId(b) == "jump-ARM_MPU");
                click(jumpMpu);
                window.UpdateLayout();
                check(search.Text.Length == 0 && ui<TextBlock>("Heading").Text == "MPU support" &&
                    ui<TextBlock>("Symbol").Text == "CONFIG_ARM_MPU" && field<ComboBox>("editor-ARM_MPU").IsVisible &&
                    ((CatalogRow?)tree.SelectedItem)?.Node?.Name == "ARM_MPU",
                    "Clicking jump-ARM_MPU navigates the tree directly to editable ARM_MPU.");

                // Re-test jump when ancestor menus are ALREADY expanded (hits SameRows fast-path in RebuildRows).
                tree.SelectedItem = window.VisibleRows.Single(r => r.Node?.Name == "ARCH_USE_MPU");
                window.UpdateLayout();
                var jumpMpuExpanded = ui<WrapPanel>("SelectorLinks").Children.OfType<Button>()
                    .Single(b => AutomationProperties.GetAutomationId(b) == "jump-ARM_MPU");
                click(jumpMpuExpanded);
                window.UpdateLayout();
                check(((CatalogRow?)tree.SelectedItem)?.Node?.Name == "ARM_MPU" &&
                    window.VisibleRows.Contains((CatalogRow)tree.SelectedItem!),
                    "Clicking jump-ARM_MPU when ancestor menus are already expanded preserves non-null Tree.SelectedItem.");
                select("RAM_START");
                check(ui<TextBlock>("State").Text.Contains("只读 · 由板级设备树 (board.cs) 硬件参数决定", StringComparison.Ordinal) &&
                    !ui<WrapPanel>("SelectorLinks").IsVisible,
                    "Hardware-locked RAM_START displays DeviceTree provenance.");
                select("OS_UART");
                check(ui<TextBlock>("State").Text.Contains("只读 · 当前板级设备树外设运行依赖", StringComparison.Ordinal),
                    "Required OS_UART displays DeviceTree peripheral dependency provenance.");
            }
            var uniqueId = select("GET_UNIQUEID");
            check(uniqueId.SessionKey.Length > 0 && uniqueId.Editable, "Converted kernel field is editable in the selected workspace.");
            pick("GET_UNIQUEID", "y");
            check(uniqueId.Value == "y" &&
                ((CatalogRow?)tree.SelectedItem)?.Node?.Name == "GET_UNIQUEID" &&
                ui<TextBlock>("State").Text.Contains("有效值  y"),
                "The session effective value appears immediately and preserves Tree.SelectedItem.");
            check(ui<TextBlock>("RuntimeUpdate").Text.Contains("最近一次会话求值"), "The window shows the latest runtime update.");
            ApplicationCommands.Save.Execute(null, window);
            compareSnapshot(userFile, "one-edit");
            File.Copy(userFile, Path.Combine(captures, "one-edit.csconfig"));
            string alternate = Path.Combine(workspace, "sim alternate.csconfig");
            FileDialogChecks.Choose(ui<Button>("WorkspaceSaveAsButton"), "另存配置选择", alternate);
            check(File.ReadAllBytes(alternate).SequenceEqual(File.ReadAllBytes(userFile)), "Save As preserved the entire single-edit document.");
            reopen(alternate);
            check(select("GET_UNIQUEID").Value == "y", "Reopened the alternate file and restored the single edit.");
            compareSnapshot(alternate, "one-edit-reopened");
            snap("kernel-runtime");
            reopen(userFile);
            select("DEV_URANDOM");
            pick("DEV_URANDOM", "y");
            pick("DEV_URANDOM", "n");
            select("FSUTILS_MKGPT");
            pick("FSUTILS_MKGPT", "y");
            var urandomSelected = select("DEV_URANDOM");
            check(urandomSelected.Value == "y" &&
                ui<TextBlock>("State").Text.Contains("只读 · 因已启用", StringComparison.Ordinal) &&
                ui<TextBlock>("State").Text.Contains("CONFIG_FSUTILS_MKGPT", StringComparison.Ordinal) &&
                ui<WrapPanel>("SelectorLinks").IsVisible,
                "Selected DEV_URANDOM shows causal provenance from FSUTILS_MKGPT.");
            var jumpMkgpt = ui<WrapPanel>("SelectorLinks").Children.OfType<Button>()
                .Single(b => AutomationProperties.GetAutomationId(b) == "jump-FSUTILS_MKGPT");
            click(jumpMkgpt);
            window.UpdateLayout();
            check(search.Text.Length == 0 && ui<TextBlock>("Symbol").Text == "CONFIG_FSUTILS_MKGPT",
                "Clicking jump-FSUTILS_MKGPT locates FSUTILS_MKGPT in the menu tree.");
            check(select("/dev/urandom algorithm", n => n.Kind == "choice").Visible, "GPT utility wakes up /dev/urandom algorithm choice.");
            ApplicationCommands.Save.Execute(null, window);
            compareSnapshot(userFile, "mkgpt");
            using (var doc = JsonDocument.Parse(File.ReadAllText(userFile)))
            {
                var urandom = doc.RootElement.GetProperty("symbols").GetProperty("CONFIG_DEV_URANDOM");
                check(urandom.GetProperty("userValue").GetString() == "n" && urandom.GetProperty("effectiveValue").GetString() == "y" &&
                    urandom.GetProperty("reasons").EnumerateArray().Any(r => r.GetProperty("inputs").EnumerateArray().Any(i => i.GetString() == "CONFIG_FSUTILS_MKGPT")),
                    "MKGPT snapshot records the explicit n, effective y and FSUTILS_MKGPT source together.");
            }
            reopen(userFile);
            alternate = Path.Combine(workspace, "kernel-apps.csconfig");
            FileDialogChecks.Choose(ui<Button>("WorkspaceSaveAsButton"), "另存配置选择", alternate);
            check(select("DEV_URANDOM").Value == "y", "Reopening restored the active MKGPT requirement.");
            select("FSUTILS_MKGPT");
            pick("FSUTILS_MKGPT", "n");
            check(select("DEV_URANDOM").Value == "n", "Removing the MKGPT requirement releases /dev/urandom.");
            select("BENCHMARK_DHRYSTONE");
            pick("BENCHMARK_DHRYSTONE", "y");
            ApplicationCommands.Save.Execute(null, window);
            compareSnapshot(alternate, "kernel-apps");
            check(File.Exists(alternate), "Saved kernel and apps choices to the active document.");
            string preview = Path.Combine(Path.GetFullPath(screenshots!), "edited.h");
            if (File.Exists(preview)) throw new IOException("Choose an empty screenshot directory.");
            var exportCmd = new System.Diagnostics.ProcessStartInfo("dotnet") { UseShellExecute = false };
            foreach (var arg in new[] { typeof(ConvertedConfig).Assembly.Location, "open-user",
                "--user-config", alternate, "--export-header", preview })
                exportCmd.ArgumentList.Add(arg);
            using (var exportProc = System.Diagnostics.Process.Start(exportCmd)!)
            {
                exportProc.WaitForExit();
                check(exportProc.ExitCode == 0, "open-user CLI exported header from saved .csconfig.");
            }
            var lines = File.ReadAllLines(preview);
            check(lines.Contains("#define CONFIG_GET_UNIQUEID 1") && lines.Contains("#define CONFIG_BENCHMARK_DHRYSTONE 1"),
                "Standalone CLI exported kernel and apps choices into the same header.");
            reopen(alternate);
            check(select("GET_UNIQUEID").Value == "y" && select("BENCHMARK_DHRYSTONE").Value == "y",
                "Reopening the workspace restored both choices.");
            snap("apps-reopened");
            void change(string symbol, string value) { select(symbol); pick(symbol, value); }
            change("LIBC_FLOATINGPOINT", "y");
            change("LIBC_FLOATINGPOINT", "n");
            change("NETUTILS_CJSON", "y");
            change("BENCHMARK_COREMARK", "y");
            select("LIBC_FLOATINGPOINT");
            check(ui<TextBlock>("State").Text.Contains("CONFIG_NETUTILS_CJSON", StringComparison.Ordinal) &&
                ui<TextBlock>("State").Text.Contains("CONFIG_BENCHMARK_COREMARK", StringComparison.Ordinal) &&
                ui<WrapPanel>("SelectorLinks").Children.OfType<Button>().Count() == 2,
                "Multi-selector LIBC_FLOATINGPOINT renders both active selector jump links.");
            string multiple = Path.Combine(workspace, "two sources.csconfig");
            FileDialogChecks.Choose(ui<Button>("WorkspaceSaveAsButton"), "另存配置选择", multiple);
            compareSnapshot(multiple, "two-sources");
            void checkSources(string saved, string value, params string[] inputs)
            {
                using var doc = JsonDocument.Parse(File.ReadAllText(saved));
                var fp = doc.RootElement.GetProperty("symbols").GetProperty("CONFIG_LIBC_FLOATINGPOINT");
                var reasons = fp.TryGetProperty("reasons", out var list) ? list.EnumerateArray().ToArray() : [];
                check(fp.GetProperty("userValue").GetString() == "n" && fp.GetProperty("effectiveValue").GetString() == value &&
                    inputs.Length == reasons.Length && inputs.All(input => reasons.Any(r =>
                        r.GetProperty("inputs").EnumerateArray().Any(item => item.GetString() == input))),
                    $"LIBC_FLOATINGPOINT user n, effective {value}, {reasons.Length} active requirements.");
            }
            checkSources(multiple, "y", "CONFIG_NETUTILS_CJSON", "CONFIG_BENCHMARK_COREMARK");
            reopen(multiple);
            change("NETUTILS_CJSON", "n");
            string removed = Path.Combine(workspace, "withdrawal.csconfig");
            FileDialogChecks.Choose(ui<Button>("WorkspaceSaveAsButton"), "另存配置选择", removed);
            checkSources(removed, "y", "CONFIG_BENCHMARK_COREMARK");
            reopen(removed);
            change("BENCHMARK_COREMARK", "n");
            ApplicationCommands.Save.Execute(null, window);
            checkSources(removed, "n");
            reopen(removed);
            check(select("LIBC_FLOATINGPOINT").Value == "n", "Reopened the original n after both requirements were withdrawn.");
            window.Close();
            return;
        }
        if (standalone)
        {
            var node = select("LIBDSP");
            check(node.Source == "nuttx/libs/libdsp/CSConfig.cs" && node.Line == 0, "Compiled C# module loaded without original locations");
            source.IsExpanded = true;
            window.UpdateLayout(); pump();
            check(!ui<TabItem>("OriginalTab").IsEnabled && ui<Button>("LocateSource").IsVisible, $"Source directory optional: migration={ui<TabItem>("OriginalTab").IsEnabled}, locate={ui<Button>("LocateSource").Visibility}, source={ui<TextBox>("Converted").Text}");
            pick("LIBDSP", "y");
            exported("#define CONFIG_LIBDSP 1");
        }
        else if (example)
        {
            click(ui<Button>("ExampleButton"));
            wait(() => window.IsEnabled && !ui<Button>("BaselineButton").IsEnabled);
            var menuEntry = window.RootMenus.Single(x => x.Node?.Prompt == "Arithmetic example");
            window.SetExpanded(menuEntry, true);
            tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, menuEntry));
            window.UpdateLayout();
            bool treeVisible(string name) => window.VisibleRows.Any(r => r.Node?.Name == name);
            var menu = menuEntry.Node!;
            var first = menu.Children.Single(n => n.Name == "SUM_FIRST");
            var result = menu.Children.Single(n => n.Name == "SUM_RESULT");
            var second = menu.Children.Single(n => n.Name == "SUM_SECOND");
            source.IsExpanded = false;
            check(ui<ConfigFields>("Fields").Children.Count == 0, "An ordinary menu shows no child editors.");
            focusItem = name =>
            {
                var row = window.VisibleRows.Single(r => r.Node?.Name == name);
                tree.SelectedItem = row;
                window.UpdateLayout();
            };
            focusItem("SUM_RESULT");
            check(!result.Editable && field<TextBlock>("value-SUM_RESULT").Text == "5" &&
                ui<TextBlock>("State").Text.Contains("只读 · 由其他配置项自动计算得出", StringComparison.Ordinal),
                "Default sum is read-only with computed provenance and equals 5");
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
                string saved = Path.Combine(scratch.FullName, "saved.csconfig");
                string old = Path.Combine(scratch.FullName, "older.csconfig");
                string updated = Path.Combine(scratch.FullName, "updated.csconfig");
                var open = ui<MenuItem>("OpenChoicesButton");
                var save = ui<MenuItem>("SaveChoicesButton");
                FileDialogChecks.Choose(save, "另存配置选择", saved);
                check(File.Exists(saved), "Native Save As dialog wrote selections");
                const string previous = """
                    {"formatVersion":4,"profile":"authoring-example","symbols":{
                      "CONFIG_SUM_FIRST":{"type":"int","effectiveValue":"6","userValue":"6","origin":"user"},
                      "CONFIG_SUM_REMOVED_INPUT":{"type":"int","effectiveValue":"27","userValue":"27","origin":"user"},
                      "CONFIG_SUM_OLD_OPERATION":{"type":"bool","effectiveValue":"y","userValue":"y","origin":"user","choice":"ARITHMETIC_OPERATION"},
                      "CONFIG_BASE_DEFCONFIG":{"type":"string","effectiveValue":"csconfig/converted","origin":"identity"}
                    }}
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
                string cliFile = Path.Combine(scratch.FullName, "cli.csconfig");
                string edit = Path.Combine(scratch.FullName, "edits.json");
                File.WriteAllText(edit, """{"SUM_FIRST":"4"}""");
                var command = new System.Diagnostics.ProcessStartInfo("dotnet") { UseShellExecute = false };
                foreach (var arg in new[] { typeof(ConvertedConfig).Assembly.Location, "export-standalone",
                    "--source", "authoring-example", "--output", Path.Combine(scratch.FullName, "cli.h"),
                    "--edits", edit, "--user-config", updated, "--save-user", cliFile })
                    command.ArgumentList.Add(arg);
                using var cli = System.Diagnostics.Process.Start(command)!;
                cli.WaitForExit();
                check(cli.ExitCode != 0 && !File.Exists(cliFile), "Unregistered example CLI cannot save a product configuration.");
            }
            finally { scratch.Delete(true); }
        }
        else
        {
            Console.WriteLine(ui<TextBlock>("Count").Text);
            check(window.VisibleRows.Count < 30 && window.VisibleRows.All(r => r.Depth == 0),
                $"Initial collapsed flat tree emits only {window.VisibleRows.Count} root rows.");
            var setup = window.RootMenus.Single(x => x.Node?.Prompt == "Build Setup");

            // Test double-click expand/collapse on ListBoxItem, ExpanderButton click, and Right/Left/Enter keyboard navigation.
            var setupRow = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            tree.SelectedItem = setupRow;
            window.UpdateLayout();
            var setupItem = (ListBoxItem)tree.ItemContainerGenerator.ContainerFromItem(setupRow);
            setupItem.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, 0, MouseButton.Left)
                { RoutedEvent = Control.MouseDoubleClickEvent });
            window.UpdateLayout();
            check(setup.IsExpanded && window.VisibleRows.Any(r => ReferenceEquals(r.ParentRow?.Entry, setup) && r.Depth == 1),
                "Double-clicking a collapsible row expands its children inline.");
            setupRow = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            setupItem = (ListBoxItem)tree.ItemContainerGenerator.ContainerFromItem(setupRow);
            setupItem.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, 0, MouseButton.Left)
                { RoutedEvent = Control.MouseDoubleClickEvent });
            window.UpdateLayout();
            check(!setup.IsExpanded && !window.VisibleRows.Any(r => ReferenceEquals(r.ParentRow?.Entry, setup)),
                "Double-clicking an expanded row collapses its subtree immediately.");

            setupRow = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            setupItem = (ListBoxItem)tree.ItemContainerGenerator.ContainerFromItem(setupRow);
            var expanderBtn = VisualDescendants<Button>(setupItem).Single();
            check((string)expanderBtn.Content == "▸", "Collapsed row displays ▸ glyph.");
            click(expanderBtn);
            window.UpdateLayout();
            setupRow = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            setupItem = (ListBoxItem)tree.ItemContainerGenerator.ContainerFromItem(setupRow);
            check(setup.IsExpanded && (string)VisualDescendants<Button>(setupItem).Single().Content == "▾",
                "Clicking ExpanderButton expands the row and switches glyph to ▾.");

            window.SetExpanded(setup, false);
            tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            window.UpdateLayout();
            var keySource = PresentationSource.FromVisual(tree)!;
            void pressKey(Key k)
            {
                tree.RaiseEvent(new KeyEventArgs(Keyboard.PrimaryDevice, keySource, 0, k)
                    { RoutedEvent = UIElement.PreviewKeyDownEvent });
                window.UpdateLayout();
            }
            pressKey(Key.Right);
            check(setup.IsExpanded && ReferenceEquals(((CatalogRow)tree.SelectedItem).Entry, setup),
                "Right arrow on collapsed menu expands it.");
            pressKey(Key.Right);
            check(((CatalogRow)tree.SelectedItem).Depth == 1 &&
                ReferenceEquals(((CatalogRow)tree.SelectedItem).ParentRow?.Entry, setup),
                "Right arrow on expanded menu selects its first child.");
            pressKey(Key.Left);
            check(ReferenceEquals(((CatalogRow)tree.SelectedItem).Entry, setup) && setup.IsExpanded,
                "Left arrow on child row jumps back to its parent menu.");
            pressKey(Key.Left);
            check(!setup.IsExpanded, "Left arrow on expanded menu collapses it.");
            pressKey(Key.Return);
            check(setup.IsExpanded, "Enter key toggles menu expansion.");

            // Expand ALL menus recursively and prove VirtualizingStackPanel Recycling Virtualization + zero TextWrapping.Wrap.
            static IEnumerable<CatalogEntry> AllEntries(IEnumerable<CatalogEntry> list)
            {
                foreach (var item in list)
                {
                    yield return item;
                    foreach (var child in AllEntries(item.Children)) yield return child;
                }
            }
            foreach (var e in AllEntries(window.RootMenus)) e.IsExpanded = true;
            window.SetExpanded(setup, true);
            window.UpdateLayout();
            pump();
            int totalExpandedRows = window.VisibleRows.Count;
            int realizedContainers = VisualDescendants<ListBoxItem>(tree).Count();
            bool noWrapInTree = VisualDescendants<TextBlock>(tree).All(tb => tb.TextWrapping == TextWrapping.NoWrap);
            check(totalExpandedRows > 400 && realizedContainers > 5 && realizedContainers < 90 && noWrapInTree,
                $"Flat virtualized ListBox realized only {realizedContainers} containers for {totalExpandedRows} expanded rows (NoWrap={noWrapInTree}).");

            foreach (var e in AllEntries(window.RootMenus)) e.IsExpanded = false;
            window.SetExpanded(setup, true);
            tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setup));
            window.UpdateLayout();
            source.IsExpanded = true;
            check(setup.Children.Count > 0, "Real Build Setup menu");
            check(!ui<WrapPanel>("SymbolPanel").IsVisible && ui<Button>("CopyTitleButton").IsVisible,
                "Plain menu hides SymbolPanel while exposing CopyTitleButton.");
            click(ui<Button>("CopyTitleButton"));
            check(window.LastCopiedText == "Build Setup" && (string)ui<Button>("CopyTitleButton").Content == "✓ 已复制",
                "CopyTitleButton copies menu title with visual confirmation.");
            sourceLines(setup.Node!, "menu \"Build Setup\"", "this.Add(new NuttxBuildSetupMenu())");
            snap("wpf-sidecar-menu");

            // Verify Kconfig comment section-divider visibility and status semantics before ShowHidden is checked.
            var boardSel = window.RootMenus.Single(x => x.Node?.Prompt == "Board Selection");
            var commonBoardComment = boardSel.Children.Single(c => c.Node is { Kind: "comment", Prompt: "Common Board Options" });
            var specificBoardComment = boardSel.Children.Single(c => c.Node is { Kind: "comment", Prompt: "Board-Specific Options" });
            check(commonBoardComment.IsComment && !window.IsEntryVisible(commonBoardComment) &&
                specificBoardComment.IsComment && !window.IsEntryVisible(specificBoardComment),
                "Empty Board Selection comment banners auto-hide when no board options are visible underneath.");

            select("DEBUG_FEATURES");
            pick("DEBUG_FEATURES", "y");
            search.Clear();
            window.UpdateLayout();
            var debugSetup = window.RootMenus.Single(x => x.Node?.Prompt == "Build Setup");
            var debugMenu = debugSetup.Children.Single(x => x.Node?.Prompt == "Debug Options");
            var syslogBanner = debugMenu.Children.Single(c => c.Node is { Kind: "comment", Prompt: "Debug SYSLOG Output Controls" });
            var osDebugBanner = debugMenu.Children.Single(c => c.Node is { Kind: "comment", Prompt: "OS Function Debug Options" });
            var driverDebugBanner = debugMenu.Children.Single(c => c.Node is { Kind: "comment", Prompt: "Driver Debug Options" });
            check(window.IsEntryVisible(syslogBanner) && window.IsEntryVisible(osDebugBanner) &&
                !window.IsEntryVisible(driverDebugBanner),
                "Non-empty debug comment banners stay visible while empty Driver Debug Options banner auto-hides at endif boundary.");
            select("OS Function Debug Options", n => n.Kind == "comment");
            check(ui<TextBlock>("Kind").Text == "分段注释" &&
                ui<TextBlock>("State").Text == "分段注释标题（仅用于归类下方选项，本身不是配置项）" &&
                !ui<TextBlock>("State").Text.Contains("只读", StringComparison.Ordinal) &&
                !ui<WrapPanel>("SymbolPanel").IsVisible &&
                ui<ConfigFields>("Fields").Children.Count == 0,
                "Selecting a comment banner displays section-divider guidance instead of Read-Only.");
            select("DEBUG_FEATURES");
            pick("DEBUG_FEATURES", "n");
            search.Clear();
            window.UpdateLayout();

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
            check(precision.Value == "2" &&
                ((CatalogRow?)tree.SelectedItem)?.Node?.Name == "LIBDSP_PRECISION" &&
                ui<TextBox>("Converted").Text.Contains("Config<int>"),
                "Real typed LibDSP declaration retains Tree.SelectedItem across right-pane edits");
            sourceLines(precision, "config LIBDSP_PRECISION", "Config<int>(\"LIBDSP_PRECISION\"");
            snap("wpf-sidecar-edit");
            foreach (var (name, file) in new[] { ("DEV_NULL", "CSConfig.cs"), ("PIPES", "CSConfig.cs") })
            {
                var node = select(name);
                check((string)ui<TabItem>("ConvertedTab").Header == file, name + " -> " + file);
                sourceLines(node, "config " + name, $"Config<bool>(\"{name}\"");
            }
            select("DEV_NULL");
            check(ui<WrapPanel>("SymbolPanel").IsVisible && ui<TextBlock>("Symbol").Text == "CONFIG_DEV_NULL" &&
                ui<Button>("CopyTitleButton").IsVisible && ui<Button>("CopyMacroButton").IsVisible,
                "Config item exposes full CONFIG_DEV_NULL macro and both copy buttons.");
            click(ui<Button>("CopyTitleButton"));
            check(window.LastCopiedText == ui<TextBlock>("Heading").Text && (string)ui<Button>("CopyTitleButton").Content == "✓ 已复制",
                "CopyTitleButton copies the option prompt.");
            click(ui<Button>("CopyMacroButton"));
            check(window.LastCopiedText == "CONFIG_DEV_NULL" &&
                (string)ui<Button>("CopyMacroButton").Content == "✓ 已复制" &&
                (string)ui<Button>("CopyTitleButton").Content == "复制名称",
                "CopyMacroButton copies CONFIG_DEV_NULL and resets CopyTitleButton.");
            select("PIPES");
            ApplicationCommands.Copy.Execute(null, tree);
            check(window.LastCopiedText == "CONFIG_PIPES" && (string)ui<Button>("CopyMacroButton").Content == "✓ 已复制",
                "Ctrl+C on Tree copies full CONFIG_PIPES macro.");
            ui<MenuItem>("TreeCopyTitleMenuItem").RaiseEvent(new RoutedEventArgs(MenuItem.ClickEvent));
            check(window.LastCopiedText == ui<TextBlock>("Heading").Text, "ContextMenu copies display name.");
            ui<MenuItem>("TreeCopyMacroMenuItem").RaiseEvent(new RoutedEventArgs(MenuItem.ClickEvent));
            check(window.LastCopiedText == "CONFIG_PIPES", "ContextMenu copies CONFIG_PIPES macro.");

            // Verify by-file grouping with and without search query (no dead expander glyph when filtered).
            var grouping = ui<ComboBox>("Grouping");
            search.Clear();
            grouping.SelectedIndex = 1;
            window.UpdateLayout();
            var miscFileRow = window.VisibleRows.Single(r => r.Source == "nuttx/drivers/misc/CSConfig.cs" && r.Depth == 0);
            check(miscFileRow.HasChildren && !miscFileRow.IsExpanded && miscFileRow.ExpanderVisibility == Visibility.Visible,
                "By-file mode without search exposes collapsible file headers.");
            search.Text = "DEV_NULL";
            window.UpdateLayout();
            var filteredFileRow = window.VisibleRows.Single(r => r.Source == "nuttx/drivers/misc/CSConfig.cs" && r.Depth == 0);
            var filteredDevNull = window.VisibleRows.Single(r => r.Node?.Name == "DEV_NULL" && r.Depth == 1);
            check(!filteredFileRow.HasChildren && filteredFileRow.ExpanderVisibility == Visibility.Hidden &&
                ReferenceEquals(filteredDevNull.ParentRow, filteredFileRow),
                "By-file search mode flatly displays matched declarations under non-collapsible file headers.");
            tree.SelectedItem = filteredDevNull;
            window.UpdateLayout();
            pressKey(Key.Left);
            check(ReferenceEquals(tree.SelectedItem, filteredFileRow),
                "Left arrow from matched declaration in by-file search mode jumps to its file header.");
            grouping.SelectedIndex = 0;
            search.Clear();
            window.UpdateLayout();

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

    static void VerifyCycleUi()
    {
        Config<int>? partA = null;
        Config<int>? partB = null;
        Config<int>? ping = null;
        Config<int>? pong = null;
        Config<bool>? ruleGate = null;
        Config<int>? cycA = null;
        Config<int>? cycB = null;

        var customModel = ConvertedConfig.FromModule(new("cycle-ui/CSConfig.cs", m =>
        {
            m.Menu("Cycle Test Menu", menu =>
            {
                partA = menu.Config("PART_A", "Part A", 40);
                partB = menu.Config("PART_B", "Part B", 60);
                partA.Changed += (_, _) => partB!.Value = 100 - partA.Value;
                partB.Changed += (_, _) => partA!.Value = 100 - partB.Value;

                ping = menu.Config("PING", "Ping", 5);
                pong = menu.Config("PONG", "Pong", 6);
                ping.Changed += (_, _) => pong!.Value = ping.Value + 1;
                pong.Changed += (_, _) => ping!.Value = pong.Value + 1;

                ruleGate = menu.Config("ENABLE_RULE_CYCLE", "Enable Rule Cycle", false);
                cycA = menu.Config<int>("CYCLE_A").Prompt("Cycle A").DefaultFrom(() => ruleGate.Value ? cycB!.Value + 1 : 1);
                cycB = menu.Config<int>("CYCLE_B").Prompt("Cycle B").DefaultFrom(() => ruleGate.Value ? cycA!.Value + 1 : 2);
            });
        }));

        var window = new CatalogWindow([], demo: true);
        window.Show();
        void pump() => window.Dispatcher.Invoke(DispatcherPriority.ApplicationIdle, () => { });
        T ui<T>(string name) where T : FrameworkElement => (T)window.FindName(name);
        var tree = ui<ListBox>("Tree");
        var search = ui<TextBox>("Search");
        var fields = ui<ConfigFields>("Fields");

        // Wait for initial load to finish, then swap in customModel via private helpers to test real WPF binding & error presentation.
        DateTime deadline = DateTime.UtcNow.AddSeconds(60);
        while (typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window) == null)
        {
            pump();
            if (DateTime.UtcNow > deadline) throw new TimeoutException("Initial window load timed out in VerifyCycleUi.");
            Thread.Sleep(20);
        }

        var oldCfg = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
        var modelChangedMethod = typeof(CatalogWindow).GetMethod("ModelChanged", BindingFlags.Instance | BindingFlags.NonPublic)!;
        var handler = (EventHandler)Delegate.CreateDelegate(typeof(EventHandler), window, modelChangedMethod);
        oldCfg.Session.Changed -= handler;
        typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.SetValue(window, customModel);
        customModel.Session.Changed += handler;
        typeof(CatalogWindow).GetMethod("IndexCatalog", BindingFlags.Instance | BindingFlags.NonPublic)!.Invoke(window, [customModel]);
        typeof(CatalogWindow).GetMethod("Filter", BindingFlags.Instance | BindingFlags.NonPublic)!.Invoke(window, [null, false]);
        window.UpdateLayout();
        pump();

        void SelectByName(string symbolName)
        {
            search.Text = symbolName;
            window.UpdateLayout();
            pump();
            var row = tree.Items.Cast<CatalogRow>().First(r => r.Node?.Name == symbolName);
            tree.SelectedItem = row;
            window.UpdateLayout();
            pump();
        }

        T Editor<T>(string id) where T : FrameworkElement =>
            fields.Children.OfType<Panel>().SelectMany(p => p.Children.OfType<T>())
                .Single(x => AutomationProperties.GetAutomationId(x) == id);

        // 1. Convergent bidirectional edit in WPF succeeds cleanly.
        SelectByName("PART_A");
        Editor<TextBox>("editor-PART_A").Text = "35";
        window.UpdateLayout();
        pump();
        if (!fields.Valid || partA!.Value != 35 || partB!.Value != 65)
            throw new InvalidOperationException($"WPF convergent edit failed: valid={fields.Valid}, A={partA?.Value}, B={partB?.Value}");

        // 2. .Changed ping-pong cycle in WPF shows exact minimal cycle error and rolls back model.
        var status = ui<TextBlock>("Status");
        SelectByName("PING");
        Editor<TextBox>("editor-PING").Text = "10";
        window.UpdateLayout();
        pump();
        const string expectedPingErr = "无法应用 PING = 10。检测到配置联动死循环（事件反复振荡未收敛）：CONFIG_PING -> CONFIG_PONG -> CONFIG_PING";
        if (fields.Valid || fields.ValidationMessage != expectedPingErr ||
            !ReferenceEquals(status.Foreground, Brushes.Firebrick) ||
            ApplicationCommands.Save.CanExecute(null, window) ||
            ping!.Value != 5 || pong!.Value != 6)
            throw new InvalidOperationException($"WPF .Changed cycle rollback/message failed: msg={fields.ValidationMessage}, ping={ping?.Value}, pong={pong?.Value}");

        // 2b. Switching selection to PART_A clears bottom Status Firebrick error immediately.
        SelectByName("PART_A");
        if (!fields.Valid || ReferenceEquals(status.Foreground, Brushes.Firebrick) ||
            status.Text.Contains("PING", StringComparison.Ordinal) ||
            !ApplicationCommands.Save.CanExecute(null, window))
            throw new InvalidOperationException($"Switching tree node after cycle error did not clear Status bar: fg={status.Foreground}, text={status.Text}");

        // 2c. Re-selecting PING, triggering error "10", then fixing in-place back to "5" clears border/status and restores Save.
        SelectByName("PING");
        var pingBox = Editor<TextBox>("editor-PING");
        pingBox.Text = "10";
        window.UpdateLayout();
        pump();
        if (fields.Valid || ApplicationCommands.Save.CanExecute(null, window) || !ReferenceEquals(pingBox.BorderBrush, Brushes.Firebrick))
            throw new InvalidOperationException("Expected invalid state on PING=10 before in-place recovery.");
        pingBox.Text = "5";
        window.UpdateLayout();
        pump();
        if (!fields.Valid || ReferenceEquals(pingBox.BorderBrush, Brushes.Firebrick) ||
            ReferenceEquals(status.Foreground, Brushes.Firebrick) ||
            status.Text.Contains("无法应用", StringComparison.Ordinal) ||
            !ApplicationCommands.Save.CanExecute(null, window))
            throw new InvalidOperationException($"In-place recovery on PING=5 failed: valid={fields.Valid}, status={status.Text}");

        // 3. Declarative rule cycle via ComboBox shows red ValidationMessage and restores ComboBox to "n".
        SelectByName("ENABLE_RULE_CYCLE");
        var gateCombo = Editor<ComboBox>("editor-ENABLE_RULE_CYCLE");
        gateCombo.SelectedItem = gateCombo.Items.Cast<ComboBoxItem>().Single(i => (string)i.Tag == "y");
        window.UpdateLayout();
        pump();
        if (fields.Valid || fields.ValidationMessage is not string gateErr ||
            !gateErr.Contains("检测到配置规则循环依赖", StringComparison.Ordinal) ||
            !gateErr.Contains("CONFIG_CYCLE_A", StringComparison.Ordinal) ||
            !gateErr.Contains("CONFIG_CYCLE_B", StringComparison.Ordinal) ||
            ruleGate!.Value || (string)((ComboBoxItem)gateCombo.SelectedItem!).Tag != "n")
            throw new InvalidOperationException($"WPF declarative cycle rollback/message failed: msg={fields.ValidationMessage}, gate={ruleGate?.Value}");

        Console.WriteLine("VerifyCycleUi passed (convergent edit + .Changed cycle rollback + declarative cycle rollback).");
        window.Hide();
    }
}
