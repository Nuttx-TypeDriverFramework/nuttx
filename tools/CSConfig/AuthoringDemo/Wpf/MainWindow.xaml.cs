using System.Collections.ObjectModel;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using Microsoft.Win32;

namespace CSConfig.AuthoringDemo.Wpf;

public partial class MainWindow : Window
{
    private readonly MenuSession session;
    private readonly ObservableCollection<MenuInfo> visibleMenus = [];
    private readonly Dictionary<string, int> menuOrder = new();
    private bool updatingMenus;
    private readonly int pageSize;
    private readonly bool nested;
    private readonly Dictionary<string, Row> rows = new();
    private readonly Dictionary<string, TextBlock> stateRows = new();
    private readonly Dictionary<string, string> invalid = new();
    private int stateChanges;
    private int page;
    private bool refreshing;

    private sealed record Row(StackPanel Container, TextBlock Caption, FrameworkElement Input, FieldKind Kind);

    internal static MainWindow NestedDemo(int size) =>
        new(menu => NestedSettings.Define(menu, size), $"嵌套配置 · {size:N0} 项", nested: true);

    internal static MainWindow NetworkTopologyDemo() => new(menu => new global::NetworkTopologyDemo.NetworkMenu().Mount(menu, "Network"), "网络拓扑");

    private void OpenNetworkTopology(object sender, RoutedEventArgs args) => NetworkTopologyDemo().Show();

    internal static MainWindow LogicDemo() => new(LogicSettings.Define, "计算与平台联动");

    internal MainWindow(Action<IMenu> define, string? heading = null, bool nested = false)
    {
        this.nested = nested;
        pageSize = nested ? 10 : 16;
        session = new MenuSession(define);
        InitializeComponent();
        ShowState.IsChecked = heading == null;
        if (heading != null) Title = DemoHeading.Text = heading;
        foreach (var menu in session.Menus)
        {
            menuOrder.Add(menu.Key, menuOrder.Count);
            if (menu.IsVisible) visibleMenus.Add(menu);
        }
        MenuPicker.ItemsSource = visibleMenus;
        MenuPicker.SelectedIndex = 0;
        Status("已载入默认配置。");
    }

    private void OpenNested(object sender, RoutedEventArgs args) =>
        NestedDemo(int.Parse((string)((MenuItem)sender).Tag)).Show();

    private void OpenLogic(object sender, RoutedEventArgs args) => LogicDemo().Show();

    private void MenuChanged(object sender, SelectionChangedEventArgs args)
    {
        if (updatingMenus) return;
        page = 0;
        RefreshView("打开菜单");
    }

    private void ToggleState(object sender, RoutedEventArgs args) { page = 0; RefreshView("字段状态"); }

    private void PreviousClick(object sender, RoutedEventArgs args) { page--; RefreshView("翻页"); }
    private void NextClick(object sender, RoutedEventArgs args) { page++; RefreshView("翻页"); }

    // Menu membership changes are independent from a field changing inside a menu.
    private bool ApplyMenuVisibility(IReadOnlyList<string> changed)
    {
        if (changed.Count == 0) return false;
        var old = MenuPicker.SelectedItem as MenuInfo;
        updatingMenus = true;
        try
        {
            foreach (string key in changed)
            {
                var menu = session.FindMenu(key);
                int index = 0;
                while (index < visibleMenus.Count && menuOrder[visibleMenus[index].Key] < menuOrder[key]) index++;
                bool present = index < visibleMenus.Count && visibleMenus[index].Key == key;
                if (present && menu?.IsVisible != true) visibleMenus.RemoveAt(index);
                else if (!present && menu?.IsVisible == true) visibleMenus.Insert(index, menu);
            }
            if (MenuPicker.SelectedIndex < 0 && visibleMenus.Count > 0) MenuPicker.SelectedIndex = 0;
        }
        finally { updatingMenus = false; }
        bool switched = old?.Key != (MenuPicker.SelectedItem as MenuInfo)?.Key;
        if (switched) page = 0;
        return switched;
    }

    private void RefreshView(string operation, string? editing = null, bool reload = false)
    {

        stateChanges = 0;
        var update = session.LastUpdate;
        var watch = Stopwatch.StartNew();
        bool switched = (editing != null || reload) && ApplyMenuVisibility(update.MenuVisibilityChanged);
        var menu = MenuPicker.SelectedItem as MenuInfo;
        var written = new List<string>();
        var created = new List<string>();
        var removed = new List<string>();
        refreshing = true;
        try
        {
            bool edit = editing != null;
            if (edit)
            {
                foreach (string key in update.Removed) invalid.Remove(key);
                foreach (string key in update.Changed)
                    if (invalid.ContainsKey(key) && session.Find(key) is { } field && (!field.IsVisible || field.IsReadOnly))
                        invalid.Remove(key);
            }

            if (!edit || switched || (menu != null && update.ChangedMenus.Contains(menu.Key)))
                SyncPage(menu?.Key, created, removed);
            // Ordinary edits resolve only the keys in the model delta.
            IEnumerable<string> keys = reload ? rows.Keys : edit ? update.Changed : [];
            foreach (string key in keys)
                if (rows.TryGetValue(key, out var row) && !created.Contains(key) &&
                    session.Find(key) is Field field && Write(row, field, editing))
                    written.Add(key);

            if (stateRows.Count > 0 && (edit || reload))
            {
                IEnumerable<string> stateKeys = reload ? stateRows.Keys : update.Changed;
                foreach (string key in stateKeys)
                    if (stateRows.TryGetValue(key, out var line) && session.Find(key) is Field field)
                        WriteState(line, field);
            }
            ExportButton.IsEnabled = SaveButton.IsEnabled = invalid.Count == 0;
        }
        finally { refreshing = false; }
        watch.Stop();
        int preview = nested ? 1 : pageSize;
        string evaluated = Paths(update.Evaluated, preview);
        Diagnostics.Text = $"{operation}  ·  共 {session.FieldCount:N0} 项  ·  当前页 {rows.Count} 项\n" +
            $"最近一次模型重算 {update.Evaluated.Count} 项 ({update.Elapsed.TotalMilliseconds:F3} ms)  {evaluated}\n" +
            $"本次界面同步 ({watch.Elapsed.TotalMilliseconds:F3} ms，不含布局绘制)  写入 {written.Count} {Paths(written, preview)}" +
            $"  新建 {created.Count} {Paths(created, preview)}  移除 {removed.Count} {Paths(removed, preview)}";
        if (ShowState.IsChecked == true) Diagnostics.Text += $"  状态行变化 {stateChanges}";
        if (nested) Diagnostics.ToolTip = $"模型求值：{Paths(update.Evaluated, pageSize)}\n控件写入：{Paths(written, pageSize)}\n新建：{Paths(created, pageSize)}\n移除：{Paths(removed, pageSize)}";
    }

    private static string Paths(IReadOnlyList<string> paths, int limit) =>
        paths.Count == 0 ? "" : string.Join("、", paths.Take(limit)) + (paths.Count > limit ? "…" : "");

    private void SyncPage(string? menu, List<string> created, List<string> removed)
    {
        bool inspect = ShowState.IsChecked == true;
        IReadOnlyList<Field> fields = menu == null ? [] : session.FieldsIn(menu);
        if (!inspect) fields = fields.Where(f => f.IsVisible).ToArray();
        int pages = Math.Max(1, (fields.Count + pageSize - 1) / pageSize);
        page = Math.Clamp(page, 0, pages - 1);
        int first = page * pageSize, end = Math.Min(first + pageSize, fields.Count);
        var visible = new HashSet<string>();
        for (int i = first; i < end; i++)
            if (fields[i].IsVisible) visible.Add(fields[i].Key);
        foreach (var entry in rows.ToArray())
        {
            if (visible.Contains(entry.Key) && session.Find(entry.Key)?.Kind == entry.Value.Kind) continue;
            ((Panel)entry.Value.Container.Parent).Children.Remove(entry.Value.Container);
            rows.Remove(entry.Key);
            removed.Add(entry.Key);
        }

        int left = 0, right = 0;
        for (int i = first; i < end; i++)
        {
            var field = fields[i];
            if (!field.IsVisible) continue;
            bool result = field.Kind == FieldKind.Computed;
            var parent = result ? Results : Editors;
            int position = result ? right++ : left++;
            if (!rows.TryGetValue(field.Key, out var row))
            {
                row = DrawField(field);
                rows.Add(field.Key, row);
                parent.Children.Insert(position, row.Container);
                Write(row, field, null);
                created.Add(field.Key);
            }
            else if (parent.Children.IndexOf(row.Container) != position)
            {
                parent.Children.Remove(row.Container);
                parent.Children.Insert(position, row.Container);
            }
        }
        SyncStateRows(inspect ? fields.Skip(first).Take(end - first) : []);
        ResultsHeading.Visibility = right > 0 ? Visibility.Visible : Visibility.Collapsed;
        StateHeading.Visibility = inspect ? Visibility.Visible : Visibility.Collapsed;
        ResultsColumn.Width = right == 0 && !inspect ? new GridLength(0) : new GridLength(2, GridUnitType.Star);
        Previous.IsEnabled = page > 0;
        Next.IsEnabled = page + 1 < pages;
        PageInfo.Text = $"第 {page + 1} / {pages} 页";
    }

    private void SyncStateRows(IEnumerable<Field> fields)
    {
        var pageFields = fields.ToArray();
        var keys = pageFields.Select(f => f.Key).ToHashSet();
        foreach (string key in stateRows.Keys.Where(k => !keys.Contains(k)).ToArray())
        {
            StateList.Children.Remove(stateRows[key]);
            stateRows.Remove(key);
            stateChanges++;
        }
        for (int i = 0; i < pageFields.Length; i++)
        {
            var field = pageFields[i];
            if (!stateRows.TryGetValue(field.Key, out var line))
            {
                line = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 4, 0, 10) };
                AutomationProperties.SetAutomationId(line, "state/" + field.Key);
                stateRows.Add(field.Key, line);
                StateList.Children.Insert(i, line);
                WriteState(line, field);
            }
            else if (StateList.Children.IndexOf(line) != i)
            {
                StateList.Children.Remove(line);
                StateList.Children.Insert(i, line);
            }
        }
    }

    private void WriteState(TextBlock line, Field field)
    {
        string Readable(string? raw) => field.Kind switch
        {
            FieldKind.Boolean when bool.TryParse(raw, out bool b) => b ? "开" : "关",
            FieldKind.Choice => field.Options.FirstOrDefault(o => o.Key == raw)?.Label ?? raw ?? "无",
            _ => raw ?? "无"
        };
        string value = field.IsActive ? Readable(field.DisplayValue) : "未激活，导出省略";
        string state = field.Label + (field.IsVisible ? "" : "（隐藏）") + (field.IsReadOnly ? "（只读）" : "");
        if (field.Kind != FieldKind.Computed)
            state += $"  ·  用户选择 {Readable(field.RequestedValue)}{(field.UserValue == null ? "（默认）" : "")}";
        state += $"\n有效值 {value}";
        if (field.RequiredBy.Count > 0)
            state += "  ·  要求来源 " + string.Join("、", field.RequiredBy.Select(k => $"{session.Find(k)?.Label ?? k}（{k}）"));
        if (line.Text != state) { line.Text = state; stateChanges++; }
    }

    private bool Write(Row row, Field field, string? editing)
    {
        string label = nested || field.Path.Count <= 1 ? field.Label :
            string.Join(" › ", field.Path.Skip(1).Append(field.Label));
        bool changed = row.Caption.Text != label;
        if (changed) row.Caption.Text = label;
        if (row.Input is Control control)
        {
            bool editable = !field.IsReadOnly;
            if (control.IsEnabled != editable) { control.IsEnabled = editable; changed = true; }
        }
        switch (row.Input)
        {
            case CheckBox check:
                bool enabled = bool.Parse(field.DisplayValue);
                if (check.IsChecked != enabled)
                {
                    check.IsChecked = enabled;
                    changed = true;
                }
                break;
            case ComboBox list:
                if (list.ItemsSource is not IEnumerable<Option> old || !old.SequenceEqual(field.Options))
                {
                    list.ItemsSource = field.Options;
                    changed = true;
                }
                if (!Equals(list.SelectedValue, field.SelectedKey))
                {
                    list.SelectedValue = field.SelectedKey;
                    changed = true;
                }
                break;
            case TextBox box:
                bool bad = invalid.TryGetValue(field.Key, out var draft);
                if (bad) box.BorderBrush = Brushes.Firebrick;
                else if (box.ReadLocalValue(Control.BorderBrushProperty) != DependencyProperty.UnsetValue)
                    box.ClearValue(Control.BorderBrushProperty);
                string value = bad ? draft! : field.DisplayValue;
                if (field.Key != editing && box.Text != value)
                {
                    box.Text = value;
                    changed = true;
                }
                break;
            case TextBlock output when output.Text != field.DisplayValue:
                output.Text = field.DisplayValue;
                changed = true;
                break;
        }
        return changed;
    }

    private Row DrawField(Field field)
    {
        var container = new StackPanel { Margin = new Thickness(Math.Max(0, field.Path.Count - 1) * (nested ? 5 : 12), 0, 0, 2) };
        if (nested)
            container.Children.Add(new TextBlock
            {
                Text = string.Join(" › ", field.Path.Skip(1)), FontSize = 11,
                Foreground = Brushes.DarkSlateGray, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 0)
            });
        var caption = new TextBlock { Margin = new Thickness(0, nested ? 1 : 8, 0, 4) };
        if (field.Kind != FieldKind.Boolean) container.Children.Add(caption);
        FrameworkElement control;
        switch (field.Kind)
        {
            case FieldKind.Boolean:
                caption.Margin = new Thickness(7, 0, 0, 0);
                var check = new CheckBox
                {
                    Content = caption, VerticalContentAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(0, 10, 0, 6)
                };
                check.Checked += (_, _) => { if (!refreshing) Edit(field.Key, bool.TrueString); };
                check.Unchecked += (_, _) => { if (!refreshing) Edit(field.Key, bool.FalseString); };
                control = check;
                break;
            case FieldKind.Choice:
                var list = new ComboBox
                {
                    DisplayMemberPath = nameof(Option.Label), SelectedValuePath = nameof(Option.Key),
                    Padding = new Thickness(8, 5, 8, 5)
                };
                list.SelectionChanged += (_, _) =>
                {
                    if (!refreshing && list.SelectedValue is string key) Edit(field.Key, key);
                };
                control = list;
                break;
            case FieldKind.Integer:
                var box = new TextBox { Padding = new Thickness(8, 5, 8, 5) };
                box.TextChanged += (_, _) => { if (!refreshing) Edit(field.Key, box.Text); };
                control = box;
                break;
            case FieldKind.Computed:
                control = new TextBlock
                {
                    FontSize = 24, FontWeight = FontWeights.SemiBold, TextWrapping = TextWrapping.Wrap,
                    Foreground = Brushes.DarkSlateGray, Margin = new Thickness(0, 0, 0, 6)
                };
                break;
            default:
                throw new InvalidOperationException($"未知字段类型 {field.Kind}");
        }
        AutomationProperties.SetAutomationId(control, field.Key);
        AutomationProperties.SetLabeledBy(control, caption);
        container.Children.Add(control);
        return new Row(container, caption, control, field.Kind);
    }

    private void Edit(string key, string raw)
    {
        try
        {
            session.Edit(key, raw);
            if (invalid.Remove(key)) rows[key].Input.ClearValue(Control.BorderBrushProperty);
            RefreshView("编辑", key);
            Status(session.Feedback);
        }
        catch (ConfigCycleException ex)
        {
            refreshing = true;
            try { Write(rows[key], session.Find(key)!, null); } finally { refreshing = false; }
            Status($"已撤销本次修改。{ex.Message}", true);
        }
        catch (Exception ex) when (ex is FormatException or OverflowException or ArgumentException)
        {
            if (rows[key].Input is ComboBox or CheckBox)
            {
                refreshing = true;
                try { Write(rows[key], session.Find(key)!, null); } finally { refreshing = false; }
                Status($"切换失败，已保留当前配置。{ex.Message}", true);
                return;
            }
            invalid[key] = raw;
            if (rows[key].Input is Control control) control.BorderBrush = Brushes.Firebrick;
            ExportButton.IsEnabled = SaveButton.IsEnabled = false;
            Status(ex is FormatException or OverflowException ? "请输入有效的 32 位整数。计算结果保留上一次有效值。" : ex.Message, true);
        }
    }

    private void Status(string message, bool error = false)
    {
        if (invalid.Count > 0 && !error)
        {
            message += $" 请修正 {string.Join("、", invalid.Keys)} 后保存。";
            error = true;
        }
        Feedback.Text = string.IsNullOrWhiteSpace(message) ? "配置已更新。" : message.Trim();
        Feedback.Foreground = error ? Brushes.Firebrick : Brushes.DarkSlateGray;
    }

    private void LoadFile(object sender, RoutedEventArgs args)
    {
        var dialog = new OpenFileDialog { Filter = "JSON 配置 (*.json)|*.json|所有文件 (*.*)|*.*" };
        if (dialog.ShowDialog(this) != true) return;
        try
        {
            session.Load(dialog.FileName);
            invalid.Clear();
            RefreshView("载入", reload: true);
            Status($"已载入 {Path.GetFileName(dialog.FileName)}。 {session.Feedback}");
        }
        catch (Exception ex) when (IsFileError(ex)) { Status($"载入失败。{ex.Message}", true); }
    }

    private void SaveFile(object sender, RoutedEventArgs args)
    {
        var dialog = new SaveFileDialog
        {
            Filter = "JSON 配置 (*.json)|*.json", DefaultExt = ".json", FileName = "配置样板.json"
        };
        if (dialog.ShowDialog(this) != true) return;
        try
        {
            session.Save(dialog.FileName);
            Status($"已保存至 {dialog.FileName}");
        }
        catch (Exception ex) when (IsFileError(ex)) { Status($"保存失败。{ex.Message}", true); }
    }

    private void ExportFile(object sender, RoutedEventArgs args)
    {
        var dialog = new SaveFileDialog
        {
            Filter = "有效配置 (*.json)|*.json", DefaultExt = ".json", FileName = "有效配置.json"
        };
        if (dialog.ShowDialog(this) != true) return;
        try
        {
            session.ExportEffective(dialog.FileName);
            Status($"已导出有效配置至 {dialog.FileName}");
        }
        catch (Exception ex) when (IsFileError(ex)) { Status($"导出失败。{ex.Message}", true); }
    }

    private static bool IsFileError(Exception ex) =>
        ex is ConfigCycleException or IOException or UnauthorizedAccessException or JsonException or InvalidDataException or FormatException or OverflowException or ArgumentException;
}
