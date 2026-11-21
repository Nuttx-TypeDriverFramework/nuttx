using System.ComponentModel;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using CSConfig.Runtime;
using Microsoft.Win32;

namespace Nuttx.CSConfig.Wpf;

public sealed record CatalogEntry(string Title, ConfigNode? Node, string? Source, IReadOnlyList<CatalogEntry> Children)
{
    public IReadOnlyList<ConfigNode> OptionAncestors { get; init; } = [];
    public bool InSelectedBranch => OptionAncestors.All(option => option.ChoiceGroup?.Value == option.OptionOwner);
    private string? visibleOption;
    private IReadOnlyList<CatalogEntry>? optionChildren;

    public IReadOnlyList<CatalogEntry> VisibleChildren()
    {
        if (Node?.IsValueChoice != true || Children.Count == 0) return Children;
        if (optionChildren == null || visibleOption != Node.Value)
        {
            visibleOption = Node.Value;
            optionChildren = Children.Where(child => child.InSelectedBranch).ToArray();
        }
        return optionChildren;
    }

    public bool IsExpanded { get; set; }
    public bool IsSelected { get; set; }

    public bool Matches(string query) => Title.Contains(query, StringComparison.OrdinalIgnoreCase)
        || (Source?.Contains(query, StringComparison.OrdinalIgnoreCase) ?? false)
        || Node?.Options.Any(option => (option.Name?.Contains(query, StringComparison.OrdinalIgnoreCase) ?? false)
            || option.Prompt.Contains(query, StringComparison.OrdinalIgnoreCase)) == true;
}

public partial class CatalogWindow : Window
{
    private ConvertedConfig? config;
    private string? customerRoot;
    private string? baseline;
    private string? lastExport;
    private string? selectionPath;
    private const string ChoicesFilter = "CSConfig 选择文件 (*.json)|*.json";
    private bool modified;
    private bool loading;
    private bool replacingTree;
    private bool example;
    private CatalogEntry[] menus = [];
    private CatalogEntry[] items = [];
    private CatalogEntry[] files = [];
    private CatalogEntry? detail;
    private ConfigNode? sourceNode;

    private ConfigWorkspace? workspace;
    private readonly bool demo;
    private readonly string[] arguments;

    public CatalogWindow() : this(Environment.GetCommandLineArgs().Skip(1).ToArray()) { }

    public CatalogWindow(string[] arguments, bool demo = false)
    {
        this.arguments = arguments;
        this.demo = demo;
        InitializeComponent();
    }

    private async void OnReady(object? sender, EventArgs e)
    {
        ContentRendered -= OnReady;
        if (demo)
        {
            WorkspaceButton.Visibility = Visibility.Collapsed;
            ExampleFiles.Visibility = BaselineButton.Visibility = Visibility.Visible;
            for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
                if (File.Exists(Path.Combine(dir.FullName, "nuttx", "CSConfig.cs"))) { customerRoot = dir.FullName; break; }
            await LoadConfig(null);
        }
        else if (arguments is ["--build-dir", var directory])
            await LoadWorkspace(directory);
        else if (arguments.Length != 0)
            Status.Text = "用法：CSConfig.Wpf.exe [--build-dir <build目录>]";
    }

    private async void OpenWorkspace(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog { Title = "选择已初始化的 build 目录" };
        if (dialog.ShowDialog(this) == true) await LoadWorkspace(dialog.FolderName);
    }

    private async Task LoadWorkspace(string directory)
    {
        if (loading || !MayDiscard()) return;
        await LoadConfig(null, buildDirectory: directory);
    }

    private void ChooseSourceRoot(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog { Title = "选择含 nuttx 和 apps 的 C# 源码目录" };
        if (dialog.ShowDialog(this) != true) return;
        customerRoot = dialog.FolderName;
        Show(detail);
    }

    private async Task LoadConfig(string? path, bool loadExample = false, string? buildDirectory = null)
    {
        if (loading) return;
        loading = true;
        IsEnabled = false;
        Status.Text = "正在读取配置描述并求值…";
        try
        {
            ConfigWorkspace? nextWorkspace = null;
            IReadOnlyList<string> warnings = [];
            var next = await Task.Run(() =>
            {
                if (buildDirectory == null)
                    return loadExample ? ConvertedConfig.LoadAuthoringExample() : ConvertedConfig.Load(baselinePath: path);
                nextWorkspace = ConfigWorkspace.Open(buildDirectory);
                return nextWorkspace.LoadModel(out warnings);
            });
            workspace = nextWorkspace;
            if (workspace != null) customerRoot = workspace.SourceRoot;
            if (config != null) config.Session.Changed -= ModelChanged;
            config = next;
            config.Session.Changed += ModelChanged;
            IndexCatalog(next);
            example = loadExample;
            ExampleButton.Content = example ? "返回 NuttX 配置" : "C# 计算示例";
            BaselineButton.IsEnabled = !example;
            Search.Clear();
            baseline = path;
            selectionPath = workspace?.UserFile;
            ShowWarnings(warnings);
            Welcome.Visibility = Visibility.Collapsed;
            Editor.Visibility = ExportButton.Visibility = Visibility.Visible;
            ExampleButton.Visibility = demo ? Visibility.Visible : Visibility.Collapsed;
            WorkspaceButton.Visibility = WorkspaceSaveButton.Visibility = workspace == null ? Visibility.Collapsed : Visibility.Visible;
            lastExport = null;
            modified = false;
            ExportButton.IsEnabled = true;
            ExportButton.Content = workspace == null ? "导出 config.h…" : $"导出 {Path.GetFileName(workspace.HeaderFile)}…";
            SourcePanel.IsExpanded = false;
            Filter();
            UpdateRuntimeStatus();
            if (example && menus.Length > 0)
            {
                Tree.UpdateLayout();
                if (Tree.ItemContainerGenerator.ContainerFromItem(menus[0]) is TreeViewItem branch)
                {
                    branch.IsExpanded = true;
                    branch.IsSelected = true;
                }
            }
        }
        catch (Exception ex)
        {
            Status.Foreground = System.Windows.Media.Brushes.Firebrick;
            Status.Text = $"配置加载失败：{ex.Message}";
        }
        finally { IsEnabled = true; loading = false; }
    }

    private long structureVersion;

    private void IndexCatalog(ConvertedConfig next)
    {
        structureVersion = next.StructureVersion;
        menus = next.Roots.Select(n => Menu(n, [])).ToArray();
        items = Flatten(menus).Concat(next.UnreachableDeclarations.Select(n => Menu(n, []))).ToArray();
        var bySource = items.Where(x => !string.IsNullOrEmpty(x.Source)).ToLookup(x => x.Source!);
        files = next.Sources.Union(bySource.Select(group => group.Key), StringComparer.Ordinal).Order(StringComparer.Ordinal).Select(file =>
            new CatalogEntry(file, null, file,
                bySource[file].Select(item => item with { Children = [] }).ToArray())).ToArray();
        var unreachable = next.UnreachableSources.ToHashSet(StringComparer.Ordinal);
        if (unreachable.Count > 0)
            menus = [..menus, new CatalogEntry("未接入当前根菜单的配置文件", null, null,
                files.Where(f => f.Source is not null && unreachable.Contains(f.Source)).ToArray())];
    }

    private void ModelChanged(object? sender, EventArgs args)
    {
        if (config == null) return;
        if (structureVersion != config.StructureVersion)
        {
            var selected = detail?.Node;
            bool expanded = detail?.IsExpanded == true;
            IndexCatalog(config);
            Filter(selected, expanded);
        }
        RefreshValues();
        UpdateRuntimeStatus();
    }

    private void UpdateRuntimeStatus()
    {
        if (config == null) return;
        var update = config.Session.LastUpdate;
        RuntimeUpdate.Text = $"会话字段 {config.Session.FieldCount:N0} 项    ·    最近一次会话求值 {update.Evaluated.Count:N0} 项    ·    变化 {update.Changed.Count:N0} 项    ·    移除 {update.Removed.Count:N0} 项";
        RuntimeUpdate.ToolTip = string.Join(Environment.NewLine, update.Changed.Concat(update.Removed).Take(30));
    }

    private static CatalogEntry Menu(ConfigNode node, IReadOnlyList<ConfigNode> owners)
    {
        string title = string.IsNullOrWhiteSpace(node.Prompt) ? node.Name ?? node.Kind : node.Prompt;
        if (!string.IsNullOrWhiteSpace(node.Name) && title != node.Name) title += "  ·  " + node.Name;
        if (node.OptionOwner != null) owners = [.. owners, node];
        IEnumerable<ConfigNode> children = node.Children;
        if (node.Kind == "choice" && !node.IsValueChoice)
            children = children.SelectMany(child => node.Options.Contains(child) ? child.Children : [child]);
        return new CatalogEntry(title, node, node.Source, children.Select(n => Menu(n, owners)).ToArray())
            { OptionAncestors = owners };
    }

    private static IEnumerable<CatalogEntry> Flatten(IEnumerable<CatalogEntry> entries)
    {
        foreach (var entry in entries)
        {
            yield return entry;
            foreach (var child in Flatten(entry.Children)) yield return child;
        }
    }

    private void FilterChanged(object sender, RoutedEventArgs e)
    {
        if (config != null && !loading) Filter();
    }

    private void Filter(ConfigNode? restore = null, bool expanded = false)
    {
        string query = Search.Text.Trim();
        if (query.StartsWith("CONFIG_", StringComparison.OrdinalIgnoreCase) && query.Length > 7) query = query[7..];
        bool matches(CatalogEntry item) => item.Matches(query);
        bool byFile = Grouping.SelectedIndex == 1;
        CatalogEntry[] result;
        if (query.Length == 0) result = byFile ? files : menus;
        else if (byFile) result = files.Select(file => file with { Children = file.Children.Where(matches).ToArray() })
            .Where(file => matches(file) || file.Children.Count != 0).ToArray();
        else result = items.Where(matches).Select(x => x with { Children = [] }).ToArray();
        CatalogEntry? restored = null;
        bool Restore(CatalogEntry entry)
        {
            if (restore == null || !entry.InSelectedBranch) return false;
            if (ReferenceEquals(entry.Node, restore) || (restore.SessionKey.Length != 0 && entry.Node?.SessionKey == restore.SessionKey))
            {
                restored = entry;
                entry.IsExpanded = expanded;
                return entry.IsSelected = true;
            }
            if (!entry.Children.Any(Restore)) return false;
            return entry.IsExpanded = true;
        }
        if (restore != null) _ = result.Any(Restore);
        replacingTree = true;
        try { Tree.ItemsSource = result; }
        finally { replacingTree = false; }
        Count.Text = query.Length == 0 ? $"{(byFile ? files.Length : items.Length):N0} {(byFile ? "个源文件" : "个节点")}" : $"{result.Length:N0} {(byFile ? "个源文件" : "个匹配节点")}";
        Show(restored);
        UpdateStatus();
    }

    private void Selected(object sender, RoutedPropertyChangedEventArgs<object> e)
    {
        if (!replacingTree) Show(e.NewValue as CatalogEntry);
    }

    private void Show(CatalogEntry? entry)
    {
        ConfigNode? node = entry?.Node;
        if (node?.Kind == "menu" && !ReferenceEquals(node, detail?.Node)) SourcePanel.IsExpanded = false;
        detail = entry;
        string query = Search.Text.Trim();
        if (query.StartsWith("CONFIG_", StringComparison.OrdinalIgnoreCase)) query = query[7..];
        sourceNode = query.Length == 0 ? node : node?.Options.FirstOrDefault(option => string.Equals(option.Name, query, StringComparison.OrdinalIgnoreCase)
            || string.Equals(option.Prompt, query, StringComparison.OrdinalIgnoreCase)) ?? node;
        bool plainMenu = node?.Kind == "menu";
        Kind.Visibility = State.Visibility = Symbol.Visibility = plainMenu ? Visibility.Collapsed : Visibility.Visible;
        SourcePanel.Visibility = entry?.Source is null ? Visibility.Collapsed : Visibility.Visible;
        OriginalTab.IsEnabled = customerRoot != null && !example;
        if (!OriginalTab.IsEnabled) ConvertedTab.IsSelected = true;
        if (SourcePanel.IsExpanded && SourcePanel.Visibility == Visibility.Visible) ShowSource();
        Kind.Text = node?.Kind.ToUpperInvariant() ?? (entry is null ? "NuttX" : "源文件");
        Heading.Text = node is null ? entry?.Title ?? "配置目录" : string.IsNullOrEmpty(node.Prompt) ? node.Name ?? node.Kind : node.Prompt;
        Symbol.Text = node?.Name ?? "";
        var field = node?.SessionKey is string key ? config?.Session.Find(key) : null;
        Breadcrumb.Text = field == null ? "" : string.Join("  ›  ", field.Path);
        Breadcrumb.Visibility = string.IsNullOrEmpty(Breadcrumb.Text) ? Visibility.Collapsed : Visibility.Visible;
        Location.Text = sourceNode?.Source ?? entry?.Source ?? workspace?.SourceSummary ?? customerRoot ?? "已加载编译的 C# 配置";
        if (sourceNode?.CsLine > 0) Location.Text += $"   ·   第 {sourceNode.CsLine} 行";
        Fields.Bind(node, EditValue, UpdateStatus, config?.Session);
        Fields.Refresh(ShowHidden.IsChecked == true, config?.ModulesEnabled ?? false);
        State.Text = "";
        UpdateNodeState();
        HelpTitle.Text = string.IsNullOrWhiteSpace(node?.Help) ? "" : "配置帮助";
        Help.Text = plainMenu && string.IsNullOrWhiteSpace(node?.Help) ? "在左侧展开菜单，选择要查看或编辑的配置项。" : node?.Help ?? "";
        HelpTitle.Visibility = string.IsNullOrEmpty(HelpTitle.Text) ? Visibility.Collapsed : Visibility.Visible;
        if (entry is null && config is not null)
        {
            State.Text = $"共载入 {items.Length:N0} 个配置和菜单节点。展开左侧菜单，或搜索配置名称。";
            if (config.Diagnostics.Count != 0)
            {
                HelpTitle.Visibility = Visibility.Visible;
                HelpTitle.Text = $"求值诊断（{config.Diagnostics.Count:N0}）";
                Help.Text = string.Join(Environment.NewLine, config.Diagnostics);
            }
        }
        if (node is null && entry?.Source is string file)
        {
            State.Text = config!.UnreachableSources.Contains(file)
                ? "该文件未接入当前配置树，可展开上方源码对照。"
                : $"此列表显示该文件中的 {entry.Children.Count:N0} 个节点。";
        }
    }

    private void ExpandSource(object sender, RoutedEventArgs e) => ShowSource();

    private string? ResolveSource(string key) => Path.IsPathFullyQualified(key) ? key : workspace != null ? workspace.ResolveSource(key) :
        customerRoot == null ? null : Path.Combine(customerRoot, key);

    private void ShowSource()
    {
        if ((sourceNode?.Source ?? detail?.Source) is not string source) return;
        ConvertedTab.Header = Path.GetFileName(source);
        string? path = ResolveSource(source);
        bool available = File.Exists(path);
        LocateSource.Visibility = available || workspace != null ? Visibility.Collapsed : Visibility.Visible;
        if (available) ShowLines(Converted, path!, sourceNode?.CsLine ?? 0);
        else Converted.Text = workspace == null ? "选择包含该 C# 文件的源码目录即可查看声明。" : $"工作区中找不到源码文件 {path ?? source}。";
        if (OriginalTab.IsSelected) ShowOriginal();
    }

    private void OriginalSelected(object sender, RoutedEventArgs e) => ShowOriginal();

    private void ShowOriginal()
    {
        if ((sourceNode?.Source ?? detail?.Source) is not string source || customerRoot is null || !OriginalTab.IsSelected) return;
        string? original = SidecarIndex.OriginalSource(source);
        string? path = original == null ? null : ResolveSource(original);
        if (!File.Exists(path))
        {
            OriginalPath.Text = "没有可用的迁移原文。";
            Original.Clear();
            return;
        }
        int line = sourceNode is { CsLine: > 0 } node && SidecarIndex.MatchesSource(source, ResolveSource)
            ? SidecarIndex.OriginalLine(source, node.CsLine) : 0;
        OriginalPath.Text = original + (sourceNode is null ? "" : line > 0 ? $"   ·   第 {line} 行" : "   ·   无对应行");
        ShowLines(Original, path!, line);
    }

    private static void ShowLines(TextBox field, string path, int line)
    {
        try
        {
            string[] lines = File.ReadAllLines(path);
            int start = Math.Max(0, line - 4);
            field.Text = string.Join(Environment.NewLine, lines.Skip(start).Take(line > 0 ? 50 : int.MaxValue)
                .Select((text, i) => $"{(start + i + 1 == line ? "›" : " ")}{start + i + 1,4}  {text}"));
            field.ScrollToHome();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { field.Text = ex.Message; }
    }

    private void UpdateNodeState()
    {
        if (detail?.Node is not { } node) return;
        State.Text = string.Join("   ·   ", new[] { node.Type,
            node.Kind is "choice" or "menu" ? "" : node.Editable ? "可编辑" : node.Visible ? "只读" : "当前不可用", node.Reason
        }.Where(s => !string.IsNullOrWhiteSpace(s)));
        if (config?.Session.Find(node.SessionKey) is not { } field)
        {
            if (node.Kind == "menu" && config?.Session.FindItem(node.SessionKey) is { } menu)
                State.Text = $"{(node.Visible ? "可见" : "已隐藏")}    ·    {(node.IsActive ? "生效" : "未生效")}    ·    {(menu.IsReadOnly ? "只读" : "可编辑")}";
            return;
        }
        string user = field.UserValue ?? "使用默认值";
        if (node.Type == "bool" && bool.TryParse(user, out bool bit)) user = bit ? "y" : "n";
        string effective = node.Value;
        if (field.Kind == global::CSConfig.AuthoringDemo.FieldKind.Choice)
        {
            effective = field.DisplayValue;
            user = field.Options.FirstOrDefault(option => option.Key == field.UserValue)?.Label ?? user;
        }
        State.Text = $"{(field.IsVisible ? "可见" : "已隐藏")}    ·    {(node.IsActive ? "生效" : "未生效")}    ·    {(field.IsReadOnly ? "只读" : "可编辑")}" +
            $"\n用户选择  {user}    ·    有效值  {(node.IsActive ? effective : "未参与配置")}";
        if (field.RequiredBy.Count != 0) State.Text += $"\n要求来源  {string.Join("、", field.RequiredBy)}";
        if (node.Reason.Length > 0) State.Text += $"\n{node.Reason}";
    }

    private void VisibilityChanged(object sender, RoutedEventArgs e)
    {
        RefreshValues();
    }

    private void RefreshValues()
    {
        UpdateNodeState();
        Tree.DataContext = ShowHidden.IsChecked == true;
        Tree.Tag = (Tree.Tag is int revision ? revision : 0) + 1;
        Fields.Refresh(ShowHidden.IsChecked == true, config?.ModulesEnabled ?? false);
    }

    private string? EditValue(ConfigNode node, string value)
    {
        if (config?.Session.Find(node.SessionKey) is not { IsReadOnly: false }) return "当前不可编辑。";
        try
        {
            config.Session.Edit(node.SessionKey, value);
            modified = true;
            lastExport = null;
            return null;
        }
        catch (Exception ex)
        {
            RefreshValues();
            return $"无法应用 {node.Name} = {value}。{ex.Message}";
        }
    }

    private async void ToggleExample(object sender, RoutedEventArgs e)
    {
        if (demo && MayDiscard()) await LoadConfig(null, !example);
    }

    private async void OpenBaseline(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog { Title = "选择基线 .config 或 defconfig", Filter = "配置文件|.config;defconfig;*.config|所有文件|*.*" };
        if (dialog.ShowDialog(this) == true && MayDiscard()) await LoadConfig(dialog.FileName);
    }

    private void OpenChoices(object sender, RoutedEventArgs e)
    {
        if (config is null) return;
        var dialog = new OpenFileDialog { Filter = ChoicesFilter, Title = "打开配置选择" };
        if (dialog.ShowDialog(this) != true || !MayDiscard()) return;
        try
        {
            config.Session.Load(dialog.FileName);
            var warnings = config.Session.RestoreWarnings;
            selectionPath = dialog.FileName;
            modified = false;
            lastExport = null;
            ShowWarnings(warnings);
            Show(detail);
            RefreshValues();
            UpdateStatus();
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "打开选择失败", MessageBoxButton.OK, MessageBoxImage.Error); }
    }

    private void ShowWarnings(IReadOnlyList<string> warnings)
    {
        RestoreMessages.Text = string.Join(Environment.NewLine, warnings);
        RestorePanel.Header = $"恢复选择时有 {warnings.Count} 条兼容提示";
        RestorePanel.Visibility = warnings.Count == 0 ? Visibility.Collapsed : Visibility.Visible;
        RestorePanel.IsExpanded = warnings.Count != 0;
    }

    private void CanSaveWorkspace(object sender, CanExecuteRoutedEventArgs e) =>
        e.CanExecute = workspace != null && !loading && Fields.Valid;

    private void SaveWorkspace(object sender, ExecutedRoutedEventArgs e)
    {
        if (workspace == null || config == null || !Fields.Valid) return;
        try
        {
            workspace.SaveUserConfig(config);
            modified = false;
            RestorePanel.Visibility = Visibility.Collapsed;
            UpdateStatus();
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "保存选择失败", MessageBoxButton.OK, MessageBoxImage.Error); }
    }

    private void SaveChoices(object sender, RoutedEventArgs e)
    {
        if (config is null || !Fields.Valid) return;
        string name = selectionPath == null ? "choices" : Path.GetFileNameWithoutExtension(selectionPath);
        if (RestorePanel.IsVisible) name += "-current";
        var dialog = new SaveFileDialog { Filter = ChoicesFilter, DefaultExt = ".json", FileName = name + ".json",
            Title = "另存配置选择", InitialDirectory = Path.GetDirectoryName(selectionPath) ?? "" };
        if (dialog.ShowDialog(this) != true) return;
        try
        {
            config.Session.Save(dialog.FileName);
            selectionPath = dialog.FileName;
            modified = false;
            RestorePanel.Visibility = Visibility.Collapsed;
            UpdateStatus();
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "保存选择失败", MessageBoxButton.OK, MessageBoxImage.Error); }
    }

    private void Export(object sender, RoutedEventArgs e)
    {
        if (config is null || !Fields.Valid) return;
        try
        {
            string? directory = workspace == null ? null : Path.GetDirectoryName(workspace.HeaderFile);
            if (directory != null) Directory.CreateDirectory(directory);
            var dialog = new SaveFileDialog { Title = "导出当前求值结果", InitialDirectory = directory ?? "",
                FileName = workspace == null ? "config.h" : Path.GetFileName(workspace.HeaderFile), Filter = "C 头文件|*.h" };
            if (dialog.ShowDialog(this) != true) return;
            config.Session.ExportEffective(dialog.FileName);
            lastExport = dialog.FileName;
            UpdateStatus();
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "导出失败", MessageBoxButton.OK, MessageBoxImage.Error); }
    }

    private void UpdateStatus()
    {
        Status.Foreground = System.Windows.Media.Brushes.DarkSlateGray;
        Status.Text = workspace != null ? $"板配置  {workspace.BoardConfig}" : example ? "C# 计算示例" : $"基线  {baseline ?? "C# 配置默认值"}";
        if (selectionPath != null) Status.Text += $"    ·    选择文件  {selectionPath}";
        if (modified) Status.Text += "    ·    选择已修改，尚未保存";
        if (lastExport != null) Status.Text += $"    ·    已导出  {lastExport}";
        if (Fields.ValidationMessage is string error)
        {
            Status.Text = error;
            Status.Foreground = System.Windows.Media.Brushes.Firebrick;
        }
    }

    private bool MayDiscard() => (!modified && Fields.Valid) || MessageBox.Show(this, "放弃尚未保存的配置选择？", "配置已修改",
        MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) == MessageBoxResult.Yes;

    private void OnClosing(object? sender, CancelEventArgs e) => e.Cancel = !MayDiscard();
}
