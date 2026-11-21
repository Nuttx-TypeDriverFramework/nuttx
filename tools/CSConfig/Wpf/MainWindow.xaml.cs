using System.ComponentModel;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using Microsoft.Win32;
using Nuttx.CSConfig.Descriptions;
using Nuttx.CSConfig.Staging;

namespace Nuttx.CSConfig.Wpf;

public partial class MainWindow : Window
{
    private sealed record Row(ConfigItem Item, Control Editor, Button Reset, TextBlock Hint);
    private sealed record Source(string Label, string? Directory);

    private ConfigSchema schema = new();
    private Source? currentSource;
    private readonly List<Row> rows = [];
    private Dictionary<string, string> selections = new(StringComparer.Ordinal);
    private Dictionary<string, string> saved = new(StringComparer.Ordinal);
    private bool rendering;
    private bool valid;
    private string? filePath;
    private const string FileFilter = "CSConfig 选择文件 (*.json)|*.json";

    public MainWindow()
    {
        InitializeComponent();
        Sources.Items.Add(new Source("Library Routines / LibDSP", null));
        for (var parent = new DirectoryInfo(AppContext.BaseDirectory); parent is not null; parent = parent.Parent)
        {
            string examples = Path.Combine(parent.FullName, "Temp", "csconfig-staging");
            if (!Directory.Exists(examples)) continue;
            foreach (var mode in new[] { "irq", "dma" })
            {
                var folder = Path.Combine(examples, mode);
                if (Directory.Exists(folder)) Sources.Items.Add(new Source($"板示例 / {mode.ToUpperInvariant()}", folder));
            }
            break;
        }
        Sources.SelectedIndex = 0;
    }

    private void BrowseBoard(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog { Title = "选择板描述生成目录", Multiselect = false };
        if (dialog.ShowDialog(this) != true) return;
        var folder = Path.GetFullPath(dialog.FolderName);
        var source = Sources.Items.Cast<Source>().FirstOrDefault(s =>
            string.Equals(s.Directory, folder, StringComparison.OrdinalIgnoreCase));
        if (source is null)
        {
            source = new Source(Path.GetFileName(folder), folder);
            Sources.Items.Add(source);
        }
        if (Equals(Sources.SelectedItem, source)) LoadSource(source);
        else Sources.SelectedItem = source;
    }

    private void SourceChanged(object sender, SelectionChangedEventArgs e)
    {
        if (Sources.SelectedItem is Source source && source != currentSource && !LoadSource(source))
            Sources.SelectedItem = currentSource;
    }

    private bool LoadSource(Source source)
    {
        var nextSchema = new ConfigSchema();
        StagingProfile? profile = null;
        try
        {
            if (source.Directory is not null) profile = StagingProfile.Load(source.Directory);
            IConfigDescription description = (IConfigDescription?)profile ?? new LibDsp();
            description.Define(nextSchema);
        }
        catch (Exception ex) when (IsFileError(ex) || ex is InvalidDataException or KeyNotFoundException)
        {
            ShowError("无法加载板描述", ex);
            return false;
        }
        // IRQ and DMA describe the same OS settings. Re-evaluate the user's choices against the new board.
        if (currentSource?.Directory is null || source.Directory is null)
        {
            if (!ConfirmDiscard()) return false;
            selections.Clear();
            saved.Clear();
            filePath = null;
        }
        schema = nextSchema;
        currentSource = source;
        Rows.Children.Clear();
        rows.Clear();
        BoardPanel.Visibility = profile is null ? Visibility.Collapsed : Visibility.Visible;
        MenuTitle.Text = profile is null ? LibDsp.MenuTitle : "板级操作系统配置";
        if (profile is not null)
        {
            var facts = profile.Facts;
            BoardSummary.Text = $"{facts.Board}   ·   {facts.Part}   ·   {facts.Cpu}   ·   Flash {facts.FlashBytes:N0} B";
            TransportSummary.Text = $"UART 硬件  {(facts.HasUart ? "有" : "无")}     DMA 硬件  {(facts.HasDma ? "有" : "无")}\n"
                + $"UART RX  {facts.UartRx.ToString().ToUpperInvariant()}     TX  {facts.UartTx.ToString().ToUpperInvariant()}"
                + $"     DMA 服务  {(facts.RequiresDma ? "需要" : "无需")}";
            BoardPath.Text = source.Directory;
            BoardPath.ToolTip = source.Directory;
        }
        foreach (var item in schema.Describe().Where(i => i.Owner is null))
            AddRow(item);
        CountLabel.Text = profile is null ? $"{rows.Count} 个配置项" : $"操作系统开关 · {rows.Count} 项";
        Refresh();
        return true;
    }

    private void AddRow(ConfigItem item)
    {
        var label = LibDsp.Labels.TryGetValue(item.Name, out var metadata) ? metadata :
            (Title: item.Name switch
            {
                "CONFIG_OS_DMA" => "DMA 服务",
                "CONFIG_OS_UART" => "UART 服务",
                _ => item.Name
            }, Help: "");
        var panel = new StackPanel { Margin = new Thickness(0, 12, 0, 12) };
        var heading = new TextBlock { Text = label.Title, FontSize = 16, FontWeight = FontWeights.SemiBold,
            TextWrapping = TextWrapping.Wrap };
        panel.Children.Add(heading);
        panel.Children.Add(new TextBlock { Text = item.Name, FontFamily = new FontFamily("Consolas"),
            FontSize = 12, Foreground = Brushes.DimGray, Margin = new Thickness(0, 2, 0, 7) });
        if (label.Help.Length > 0)
        {
            var help = new Expander { Header = "选项说明", FontSize = 12, Margin = new Thickness(0, 0, 0, 6),
                Content = new TextBlock { Text = label.Help, TextWrapping = TextWrapping.Wrap,
                    Margin = new Thickness(18, 5, 0, 6) } };
            panel.Children.Add(help);
        }
        var controls = new StackPanel { Orientation = Orientation.Horizontal };
        Control editor;
        if (item.Kind == ConfigKind.Bool)
        {
            var check = new CheckBox { Content = "启用", VerticalAlignment = VerticalAlignment.Center };
            check.Click += (_, _) => Edit(item.Name, check.IsChecked == true ? "y" : "n");
            editor = check;
        }
        else if (item.Kind is null or ConfigKind.Tristate)
        {
            var combo = new ComboBox { MinWidth = 90, ItemsSource = item.Kind is null ? item.Options : new[] { "n", "m", "y" } };
            combo.SelectionChanged += (_, _) => { if (combo.SelectedItem is string value) Edit(item.Name, value); };
            editor = combo;
        }
        else
        {
            var field = new TextBox { Width = 160, Padding = new Thickness(6, 3, 6, 3) };
            field.TextChanged += (_, _) => Edit(item.Name, field.Text);
            editor = field;
        }
        AutomationProperties.SetName(editor, $"{label.Title} ({item.Name})");
        controls.Children.Add(editor);
        var reset = new Button { Content = "恢复默认", Padding = new Thickness(8, 3, 8, 3),
            Margin = new Thickness(12, 0, 0, 0), FontSize = 12 };
        AutomationProperties.SetName(reset, $"恢复 {item.Name} 的默认值");
        reset.Click += (_, _) => { selections.Remove(item.Name); Refresh(); };
        controls.Children.Add(reset);
        panel.Children.Add(controls);
        var hint = new TextBlock { FontSize = 12, Foreground = Brushes.DarkSlateGray,
            TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 6, 0, 0) };
        panel.Children.Add(hint);
        Rows.Children.Add(new Border { BorderBrush = Brushes.Gainsboro, BorderThickness = new Thickness(0, 1, 0, 0), Child = panel });
        rows.Add(new Row(item, editor, reset, hint));
    }

    private void Edit(string name, string value)
    {
        if (rendering) return;
        selections[name] = value;
        Refresh();
    }

    private bool Dirty => selections.Count != saved.Count ||
        selections.Any(pair => !saved.TryGetValue(pair.Key, out var value) || pair.Value != value);

    private void Refresh()
    {
        rendering = true;
        try
        {
            Title = (Dirty ? "* " : "") + "CSConfig";
            FileLabel.Text = filePath is null ? "未命名" : Path.GetFileName(filePath);
            FileLabel.ToolTip = filePath;
            foreach (var row in rows)
            {
                row.Reset.IsEnabled = selections.ContainsKey(row.Item.Name);
                Display(row.Editor, selections.GetValueOrDefault(row.Item.Name) ?? row.Item.Default);
                row.Hint.Text = DefaultHint(row.Item);
            }

            var result = schema.Evaluate(selections).ToDictionary(v => v.Name, v => v.Value);
            foreach (var row in rows)
            {
                var item = row.Item;
                var effective = item.Kind is null
                    ? item.Options.FirstOrDefault(option => result[option] == "y")
                    : result[item.Name];
                row.Editor.IsEnabled = effective is not null;
                string display = selections.GetValueOrDefault(item.Name) ?? effective ?? item.Default;
                Display(row.Editor, display);
                row.Hint.Text = effective is null
                    ? "未启用 · 需要 " + string.Join("、", item.DependsOn.Where(dep => result[dep] is null or "n"))
                    : DefaultHint(item) + (selections.ContainsKey(item.Name) ? "  ·  已指定" : "");
            }
            valid = true;
            Status.Text = Dirty ? "选择已修改，尚未保存。" : filePath is null ? "使用默认配置。" : "选择已与文件同步。";
        }
        catch (ArgumentException ex)
        {
            valid = false;
            Status.Text = $"{ex.Message}  请修正输入或将对应项恢复默认。";
        }
        finally
        {
            rendering = false;
            Status.Foreground = valid ? Brushes.DarkSlateGray : Brushes.Firebrick;
            CommandManager.InvalidateRequerySuggested();
        }
    }

    private static string DefaultHint(ConfigItem item) => item.RequiredReason is null ?
        $"默认值 {item.Default}" : $"必须启用 · {item.RequiredReason}";

    private static void Display(Control editor, string value)
    {
        switch (editor)
        {
            case CheckBox check: check.IsChecked = value == "y"; break;
            case ComboBox combo: combo.SelectedItem = value; break;
            case TextBox field when field.Text != value: field.Text = value; break;
        }
    }

    private void OpenExecuted(object sender, ExecutedRoutedEventArgs e)
    {
        var dialog = new OpenFileDialog { Filter = FileFilter, Title = "打开配置选择" };
        if (dialog.ShowDialog(this) != true) return;
        try
        {
            var loaded = ConfigPublication.ReadSelections(dialog.FileName);
            schema.Evaluate(loaded);
            if (!ConfirmDiscard()) return;
            selections = new(loaded, StringComparer.Ordinal);
            saved = new(selections, StringComparer.Ordinal);
            filePath = dialog.FileName;
            Refresh();
        }
        catch (Exception ex) when (IsFileError(ex))
        {
            ShowError("打开失败", ex);
        }
    }

    private void CanSave(object sender, CanExecuteRoutedEventArgs e) => e.CanExecute = valid;
    private void SaveExecuted(object sender, ExecutedRoutedEventArgs e) => SaveFile();

    private bool SaveFile()
    {
        if (!valid) return false;
        var dialog = new SaveFileDialog { Filter = FileFilter, DefaultExt = ".json",
            FileName = Path.GetFileName(filePath) ?? (currentSource?.Directory is null ? "libdsp.json" : "os-selections.json"),
            InitialDirectory = Path.GetDirectoryName(filePath) ?? "",
            Title = "保存配置选择" };
        if (dialog.ShowDialog(this) != true) return false;
        try
        {
            schema.Evaluate(selections);
            ConfigPublication.WriteSelections(dialog.FileName, selections);
            filePath = dialog.FileName;
            saved = new(selections, StringComparer.Ordinal);
            Refresh();
            return true;
        }
        catch (Exception ex) when (IsFileError(ex))
        {
            ShowError("保存失败", ex);
            return false;
        }
    }

    private bool ConfirmDiscard()
    {
        if (!Dirty) return true;
        return MessageBox.Show(this, "放弃当前未保存的更改？", "配置已修改",
            MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) == MessageBoxResult.Yes;
    }

    private void WindowClosing(object? sender, CancelEventArgs e) => e.Cancel = !ConfirmDiscard();

    private static bool IsFileError(Exception ex) => ex is IOException or UnauthorizedAccessException
        or ArgumentException or FormatException or JsonException or InvalidOperationException;
    private void ShowError(string title, Exception ex) =>
        MessageBox.Show(this, ex.Message, title, MessageBoxButton.OK, MessageBoxImage.Error);
}
