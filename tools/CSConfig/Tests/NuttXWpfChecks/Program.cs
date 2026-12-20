using System.IO;
using System.Reflection;
using System.Text.Json;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.Runtime;
using CSConfig.Wpf;

internal static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        _ = new Application { ShutdownMode = ShutdownMode.OnExplicitShutdown };
        SynchronizationContext.SetSynchronizationContext(new DispatcherSynchronizationContext());
        if (args is ["--board-dll-check"])
        {
            BoardAssemblyChecks.Run(ResolveCliDll());
            return 0;
        }
        if (args is ["--workspace-check", var a, var b, var captures])
        {
            WorkspaceChecks.Run(a, b, captures);
            return 0;
        }
        if (args is ["--menu-layout", var build, var pictures])
        {
            Directory.CreateDirectory(pictures);
            Run(pictures, workspace: Path.GetFullPath(build), layoutOnly: true);
            return 0;
        }
        if (args is ["--runtime-workspace", var directory, var images])
        {
            Directory.CreateDirectory(images);
            Run(images, workspace: Path.GetFullPath(directory));
            return 0;
        }
        string? screenshots = args.Length == 1 ? Path.GetFullPath(args[0]) : null;
        if (screenshots != null) Directory.CreateDirectory(screenshots);
        Run(screenshots);
        return 0;
    }

    static string ResolveCliDll()
    {
        string baseDir = AppContext.BaseDirectory;
        string direct = Path.Combine(baseDir, "CSConfig.Cli.dll");
        if (File.Exists(direct) && File.Exists(Path.Combine(baseDir, "CSConfig.Cli.runtimeconfig.json")))
            return direct;

        string configDir = Path.GetFileName(baseDir.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
        string sibling = Path.GetFullPath(Path.Combine(baseDir, "..", "..", "CSConfig.Cli", configDir, "CSConfig.Cli.dll"));
        if (File.Exists(sibling))
            return sibling;

        for (var dir = new DirectoryInfo(baseDir); dir != null; dir = dir.Parent)
        {
            string csproj = Path.Combine(dir.FullName, "Cli", "CSConfig.Cli.csproj");
            if (!File.Exists(csproj)) continue;
            foreach (string cfg in new[] { "Release", "Debug" })
            {
                string candidate = Path.Combine(dir.FullName, "Cli", "bin", cfg, "net10.0", "CSConfig.Cli.dll");
                if (File.Exists(candidate))
                    return candidate;
            }
        }

        throw new FileNotFoundException("Cannot locate CSConfig.Cli.dll for open-user subprocess verification.");
    }

    static void Run(string? screenshots, string? workspace = null, bool layoutOnly = false)
    {
        if (!layoutOnly && workspace != null && File.Exists(Path.Combine(workspace, "product.csconfig")))
            throw new ArgumentException("Choose a scratch workspace without user selections.");

        var host = new NuttXHostAdapter();
        var window = workspace == null
            ? new CatalogWindow([], demo: true, host: host)
            : new CatalogWindow(["--workspace", workspace], host: host);

        if (workspace == null && host.SourceOrigins.FindDefaultSourceRoot(Directory.GetCurrentDirectory()) is { } root)
            typeof(CatalogWindow).GetField("customerRoot", BindingFlags.Instance | BindingFlags.NonPublic)!
                .SetValue(window, root);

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
        void pick(string name, string value)
        {
            var combo = field<ComboBox>("editor-" + name);
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == value);
        }
        void type(string name, string text)
        {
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
            var model = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
            string header = Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".h");
            try
            {
                host.ConfigExporter.Export(model, new ConfigExportOptions(header));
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
            var hostMenu = branch(setup, "Build Host Platform");
            var combo = currentChoice();
            var options = combo.Items.Cast<ComboBoxItem>().ToArray();
            check(options.Select(o => (string)o.Content).SequenceEqual(["Linux", "macOS", "Windows", "Other"]), "Build Host Platform offers Linux, macOS, Windows, Other.");
            check(!childrenOf(hostMenu).Any(r => options.Any(o => (string)o.Tag == r.Node?.Name)), "The host tree contains no duplicate candidate fields.");
            open(combo); snap("03-host-options", combo); combo.IsDropDownOpen = false;
            string saved = (string)((ComboBoxItem)combo.SelectedItem).Tag;
            combo.SelectedItem = options.Single(o => (string)o.Tag == "HOST_WINDOWS");
            window.UpdateLayout(); pump();
            var environment = childrenOf(hostMenu).Single(r => r.Node?.Prompt == "Windows Build Environment");
            check(environment.Node!.Visible, "Windows Build Environment appears beneath the host choice.");
            branch(hostMenu, "Windows Build Environment");
            check(currentChoice().Items.Count > 0, "The Windows-specific choice is editable.");
            snap("04-windows-subtree");
            tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, hostMenu));
            window.UpdateLayout();
            combo = currentChoice();
            combo.SelectedItem = combo.Items.Cast<ComboBoxItem>().Single(o => (string)o.Tag == "HOST_LINUX");
            window.UpdateLayout(); pump();
            check(!childrenOf(hostMenu).Any(r => r.Node?.Prompt == "Windows Build Environment"), "Linux removes the Windows-specific subtree.");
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
                window = new CatalogWindow([file], host: host);
                window.Show();
                tree = ui<ListBox>("Tree");
                search = ui<TextBox>("Search");
                wait(() => window.IsEnabled && ui<Grid>("Editor").IsVisible);
            }
            void compareSnapshot(string saved, string stage)
            {
                var live = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
                using (var prodDoc = JsonDocument.Parse(File.ReadAllText(saved)))
                {
                    var root = prodDoc.RootElement;
                    check(root.GetProperty("kind").GetString() == "product" &&
                          !root.TryGetProperty("formatVersion", out _) &&
                          !root.TryGetProperty("profile", out _) &&
                          !root.TryGetProperty("snapshot", out _),
                        $"{stage}: saved .csconfig is pure without formatVersion, profile, or snapshot.");
                }
                string reference = Path.Combine(captures, stage + ".config");
                string snapFile = Path.Combine(captures, stage + "-snapshot.json");
                host.ConfigExporter.Export(live, new ConfigExportOptions(Path.Combine(captures, stage + ".h"), reference));
                live.SaveDiagnosticSnapshot(snapFile);
                var expected = File.ReadAllLines(reference);
                using var doc = JsonDocument.Parse(File.ReadAllText(snapFile));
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
                check(window.JumpToLockedSymbol("OS_UART") &&
                    ui<TextBlock>("State").Text.Contains("只读 · 当前板级设备树外设运行依赖", StringComparison.Ordinal),
                    "Required OS_UART displays DeviceTree peripheral dependency provenance.");
                ui<CheckBox>("ShowHidden").IsChecked = false;
                window.UpdateLayout();

                // Verify HardwareTab in real NuttX H723 workspace.
                var hwTab = ui<TabItem>("HardwareTab");
                check(hwTab.Visibility == Visibility.Visible, "HardwareTab is visible in hardware-backed workspace.");
                hwTab.IsSelected = true;
                window.UpdateLayout();
                check(ui<TextBlock>("HwMainBoard").Text.Length > 0 &&
                    ui<TextBlock>("HwChip").Text.Contains("STM32H723", StringComparison.Ordinal) &&
                    ui<DataGrid>("HwDevicesGrid").Items.Count >= 2 &&
                    ui<DataGrid>("HwLockedSymbolsGrid").Items.Count > 0,
                    "HardwareTab renders H723 summary, devices, and locked symbols.");
                ui<TabItem>("ConfigTab").IsSelected = true;
                window.UpdateLayout();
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
            using (var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(captures, "mkgpt-snapshot.json"))))
            {
                var urandom = doc.RootElement.GetProperty("symbols").GetProperty("CONFIG_DEV_URANDOM");
                check(urandom.GetProperty("userValue").GetString() == "n" && urandom.GetProperty("effectiveValue").GetString() == "y" &&
                    urandom.GetProperty("reasons").EnumerateArray().Any(r => r.GetProperty("inputs").EnumerateArray().Any(i => i.GetString() == "CONFIG_FSUTILS_MKGPT")),
                    "MKGPT diagnostic snapshot records the explicit n, effective y and FSUTILS_MKGPT source together.");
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
            foreach (var arg in new[] { ResolveCliDll(), "--host", typeof(NuttXHostAdapter).Assembly.Location, "open-user",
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
                var live = (ConvertedConfig)typeof(CatalogWindow).GetField("config", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(window)!;
                string diag = Path.Combine(captures, Path.GetFileNameWithoutExtension(saved) + "-diag.json");
                live.SaveDiagnosticSnapshot(diag);
                using var doc = JsonDocument.Parse(File.ReadAllText(diag));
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

        // Default NuttX catalog check
        var setupMenu = window.RootMenus.Single(x => x.Node?.Prompt == "Build Setup");
        source.IsExpanded = true;
        tree.SelectedItem = window.VisibleRows.Single(r => ReferenceEquals(r.Entry, setupMenu));
        window.UpdateLayout();
        check(setupMenu.Children.Count > 0, "Real Build Setup menu");
        sourceLines(setupMenu.Node!, "menu \"Build Setup\"", "this.Add(new NuttxBuildSetupMenu())");
        snap("wpf-sidecar-menu");

        var boardSel = window.RootMenus.Single(x => x.Node?.Prompt == "Board Selection");
        var commonBoardComment = boardSel.Children.Single(c => c.Node is { Kind: "comment", Prompt: "Common Board Options" });
        check(commonBoardComment.IsComment && !window.IsEntryVisible(commonBoardComment),
            "Empty Board Selection comment banners auto-hide.");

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
        check(precision.Value == "2" && ui<TextBox>("Converted").Text.Contains("Config<int>"),
            "Real typed LibDSP declaration retains Tree.SelectedItem across right-pane edits");
        sourceLines(precision, "config LIBDSP_PRECISION", "Config<int>(\"LIBDSP_PRECISION\"");
        snap("wpf-sidecar-edit");
        foreach (var (name, file) in new[] { ("DEV_NULL", "CSConfig.cs"), ("PIPES", "CSConfig.cs") })
        {
            var node = select(name);
            check((string)ui<TabItem>("ConvertedTab").Header == file, name + " -> " + file);
            sourceLines(node, "config " + name, $"Config<bool>(\"{name}\"");
        }
        var hostChoice = select("Build Host Platform", n => n.Kind == "choice");
        var hostOptions = field<ComboBox>("editor-Build Host Platform");
        var choices = hostOptions.Items.Cast<ComboBoxItem>().ToArray();
        hostOptions.SelectedItem = choices.Single(c => (string)c.Tag == "HOST_MACOS");
        check(hostChoice.Options.Single(c => c.Name == "HOST_MACOS").Value == "y" && hostChoice.Options.Count(c => c.Value == "y") == 1,
            "Build Host Platform selects macOS exclusively");
        sourceLines(hostChoice, "choice", ".Choice<HostPlatform>(");
        snap("wpf-sidecar-choice");
        exported("#define CONFIG_HOST_MACOS 1", "#define CONFIG_LIBDSP_PRECISION 2");
        BoardAssemblyChecks.Run(ResolveCliDll());
        Console.WriteLine("NuttXWpfChecks passed.");
        window.Hide();
    }
}
